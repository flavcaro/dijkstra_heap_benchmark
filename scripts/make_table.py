import math
import os
from pathlib import Path
import platform
import subprocess

import matplotlib
matplotlib.use("Agg")  # Genera i grafici in background senza bloccare il ciclo
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

# 1. Configurazione Percorsi
RESULTS_DIR = Path("results")
RESULTS_DIR.mkdir(parents=True, exist_ok=True)

required_columns = {
    "family", "dataset", "graph_id", "n", "directed_edges", "attachment",
    "seed", "algorithm", "run", "time_ms", "pq_pushes", "pq_pops",
    "decrease_key_calls", "edge_relax_attempts", "successful_relaxations",
    "stale_entries_discarded", "settled_nodes"
}

algorithm_labels = {
    "binary_heap_lazy": "Binary heap (lazy)",
    "dary_heap": "4-ary heap",
    "pairing_heap": "Pairing heap",
}
algorithm_order = ["Binary heap (lazy)", "4-ary heap", "Pairing heap"]

# Colori coerenti tra grafici a linee, a barre e annotazioni
algorithm_colors = {
    "Binary heap (lazy)": "#1f77b4",
    "4-ary heap": "#ff7f0e",
    "Pairing heap": "#2ca02c",
}

counter_columns = [
    "pq_pushes", "pq_pops", "decrease_key_calls", "edge_relax_attempts",
    "successful_relaxations", "stale_entries_discarded", "settled_nodes"]


# Funzioni di utilità per etichette e ordinamento
def dataset_label(row: pd.Series) -> str:
    fam = row["family"]
    if fam == "ba_scaling":
        return f"BA scaling (n={int(row['n'] / 1000)}k)"
    if fam == "ba_density":
        return f"BA density (a={int(row['attachment'])})" if row['attachment'] > 0 else f"Rand Dens (e={int(row['directed_edges'] / 1000)}k)"
    if fam in ["rand_scaling", "random_scaling"]:
        return f"Rand scaling (n={int(row['n'] / 1000)}k)"
    if fam == "rand_density":
        return f"Rand density (m={int(row['directed_edges'] / 1000)}k)"
    if fam == "grid":
        side = int(math.sqrt(row["n"]))
        return f"Grid {side}x{side}"
    return str(row["dataset"])


def dataset_order_key(row: pd.Series) -> int:
    fam = row["family"]
    if fam in ["ba_scaling", "rand_scaling", "random_scaling", "grid"]:
        return int(row["n"])
    return int(row["directed_edges"])


def save_table(table: pd.DataFrame, base_name: str, digits: int = 4) -> None:
    table.to_csv(RESULTS_DIR / f"{base_name}.csv")
    with open(RESULTS_DIR / f"{base_name}.txt", "w", encoding="utf-8") as f:
        f.write(table.to_string())
    with open(RESULTS_DIR / f"{base_name}.md", "w", encoding="utf-8") as f:
        rounded = table.round(digits)
        try:
            f.write(rounded.to_markdown())
        except ImportError:
            f.write(rounded.to_string())


def build_pivot(summary: pd.DataFrame, value_col: str, family: str | None = None) -> pd.DataFrame:
    data = summary.copy()
    if family is not None:
        data = data[data["family"] == family]

    table = data.pivot_table(index="dataset_label", columns="algorithm_label", values=value_col, aggfunc="mean")

    ordered_index = (
        data[["dataset_label", "dataset_order"]]
        .drop_duplicates()
        .sort_values("dataset_order")["dataset_label"]
    )
    ordered_index = ordered_index.drop_duplicates().tolist()

    return table.reindex(index=ordered_index, columns=[c for c in algorithm_order if c in table.columns])


def _format_point_label(x_col: str, value: float) -> str:
    """Formatta l'etichetta di un punto sull'asse x (es. 'n=1k', 'a=16', 'm=200k')."""
    if x_col in ("n", "directed_edges"):
        prefix = "n" if x_col == "n" else "m"
        if value >= 1000:
            k = value / 1000
            return f"{prefix}={k:.0f}k" if k == int(k) else f"{prefix}={k:.1f}k"
        return f"{prefix}={value:.0f}"
    if x_col == "attachment":
        return f"a={value:.0f}"
    return f"{x_col}={value}"


def plot_line(summary: pd.DataFrame, family: str, filename: str, title: str, x_col: str, x_label: str) -> None:
    data = summary[summary["family"] == family].copy().sort_values(x_col)
    if data.empty:
        return

    fig, ax = plt.subplots(figsize=(8, 5.6))
    curves = {}
    for algorithm in algorithm_order:
        group = data[data["algorithm_label"] == algorithm].sort_values(x_col)
        if group.empty:
            continue
        color = algorithm_colors.get(algorithm)
        ax.plot(group[x_col], group["time_ms_mean"], marker="o", label=algorithm, color=color, zorder=3)
        if "time_ms_std" in group.columns:
            ax.fill_between(
                group[x_col],
                group["time_ms_mean"] - group["time_ms_std"],
                group["time_ms_mean"] + group["time_ms_std"],
                color=color, alpha=0.15, zorder=1,
            )
        curves[algorithm] = group.reset_index(drop=True)

    # --- Annotazioni automatiche: speedup di 4-ary e Pairing heap, punto per punto ---
    # Le tre strutture dati sono l'oggetto del confronto, quindi entrambe le code
    # "eager" vengono annotate rispetto al binary heap (la baseline).
    if "Binary heap (lazy)" in curves and "4-ary heap" in curves:
        b = curves["Binary heap (lazy)"][[x_col, "time_ms_mean"]].rename(columns={"time_ms_mean": "binary_ms"})
        d = curves["4-ary heap"][[x_col, "time_ms_mean"]].rename(columns={"time_ms_mean": "dary_ms"})
        merged = pd.merge(b, d, on=x_col).sort_values(x_col).reset_index(drop=True)
        merged["speedup"] = merged["binary_ms"] / merged["dary_ms"]

        has_pairing = "Pairing heap" in curves
        if has_pairing:
            p = curves["Pairing heap"][[x_col, "time_ms_mean"]].rename(columns={"time_ms_mean": "pairing_ms"})
            merged = pd.merge(merged, p, on=x_col, how="left").sort_values(x_col).reset_index(drop=True)
            merged["pairing_speedup"] = merged["binary_ms"] / merged["pairing_ms"]

        # Margine verticale extra per fare spazio alle etichette/box
        ymin, ymax = ax.get_ylim()
        ax.set_ylim(ymin - 0.05 * (ymax - ymin), ymax + 0.28 * (ymax - ymin))

        # Etichetta di speedup su ogni punto del 4-ary heap
        for _, row in merged.iterrows():
            above = row["dary_ms"] >= row["binary_ms"]
            ax.annotate(
                f"{row['speedup']:.2f}x",
                xy=(row[x_col], row["dary_ms"]),
                xytext=(0, 11 if above else -15),
                textcoords="offset points", ha="center", va="bottom" if above else "top",
                fontsize=8, color=algorithm_colors["4-ary heap"], fontweight="bold", zorder=6,
            )

        # Etichetta di speedup su ogni punto del Pairing heap (stessa logica,
        # colore verde, sull'altra curva). Se il punto pairing e' vicino (in
        # frazione dell'asse y) al punto 4-ary, la separazione base di 11-15pt
        # non basta e le due etichette finiscono quasi sovrapposte -- capita
        # spesso a inizio scala, dove tutte le curve partono ravvicinate.
        # In quel caso si aumenta l'offset per allontanare l'etichetta verde.
        if has_pairing:
            ymin2, ymax2 = ax.get_ylim()
            yrange2 = ymax2 - ymin2 if ymax2 > ymin2 else 1
            for _, row in merged.iterrows():
                if pd.isna(row["pairing_ms"]):
                    continue
                above = row["pairing_ms"] >= row["binary_ms"]
                base = 11 if above else -15
                gap_frac = abs(row["pairing_ms"] - row["dary_ms"]) / yrange2
                extra = (18 if above else -18) if gap_frac < 0.06 else 0
                ax.annotate(
                    f"{row['pairing_speedup']:.2f}x",
                    xy=(row[x_col], row["pairing_ms"]),
                    xytext=(0, base + extra),
                    textcoords="offset points", ha="center", va="bottom" if above else "top",
                    fontsize=8, color=algorithm_colors["Pairing heap"], fontweight="bold", zorder=6,
                )

        # Box di dettaglio su primo, centrale e ultimo punto (3 punti di
        # riferimento: partenza, meta' scala, arrivo). Stesso principio di
        # ancoraggio ibrido spiegato sopra: freccia in coordinate dati,
        # testo in coordinate "axes fraction" per restare sempre in una
        # zona libera a prescindere dalla scala dei dati. Include tutte e
        # tre le strutture dati, non solo binary/4-ary.
        mid_idx = len(merged) // 2
        box_points = [(0, "left", 0.20)]
        if mid_idx not in (0, len(merged) - 1):
            box_points.append((mid_idx, "center", 0.50))
        box_points.append((len(merged) - 1, "right", 0.80))

        for idx, side, x_frac in box_points:
            row = merged.iloc[idx]
            label = _format_point_label(x_col, row[x_col])
            text = (f"{label}\nBinary {row['binary_ms']:.3g} ms\n"
                    f"4-ary {row['dary_ms']:.3g} ms ({row['speedup']:.2f}x)")
            if has_pairing and not pd.isna(row["pairing_ms"]):
                text += f"\nPairing {row['pairing_ms']:.3g} ms ({row['pairing_speedup']:.2f}x)"
            y_frac = 0.66 if side != "center" else 0.90
            ax.annotate(
                text,
                xy=(row[x_col], row["binary_ms"]), xycoords="data",
                xytext=(x_frac, y_frac), textcoords="axes fraction",
                ha="center", va="center",
                fontsize=8, color=algorithm_colors["Binary heap (lazy)"], fontweight="bold",
                bbox=dict(boxstyle="round,pad=0.35", fc="white",
                          ec=algorithm_colors["Binary heap (lazy)"], lw=1.1, alpha=0.95),
                arrowprops=dict(arrowstyle="-", color=algorithm_colors["Binary heap (lazy)"], lw=0.9),
                zorder=6,
            )

        # Etichetta automatica del fenomeno (costante / crescente / decrescente /
        # si inverte / non monotono). Il quinto stato e' importante: una regressione
        # lineare da sola puo' dire "decrescente" anche quando i punti intermedi
        # oscillano sopra e sotto la retta (es. un picco a meta' serie) -- in quel
        # caso la sintesi "cresce"/"cala" sarebbe fuorviante, meglio dirlo onestamente.
        speedups = merged["speedup"].values
        xs = merged[x_col].values.astype(float)
        phenomenon = None
        if len(xs) >= 2 and xs.max() > xs.min():
            x_norm = (xs - xs.min()) / (xs.max() - xs.min())
            slope = np.polyfit(x_norm, speedups, 1)[0]
            crosses_one = (speedups[0] - 1.0) * (speedups[-1] - 1.0) < 0

            # "Quanto cammino fa avanti e indietro" rispetto al puro spostamento netto:
            # se la somma dei movimenti punto-punto e' molto piu' grande dello
            # spostamento netto (inizio -> fine), la serie non e' monotona.
            diffs = np.diff(speedups)
            total_variation = np.abs(diffs).sum()
            net_change = speedups[-1] - speedups[0]
            spread = speedups.max() - speedups.min()
            is_non_monotonic = (
                spread > 0.06  # non e' solo rumore numerico attorno a un valore piatto
                and total_variation > 1.25 * abs(net_change) + 1e-9
            )

            if is_non_monotonic:
                phenomenon = f"4-ary: andamento non monotono (oscilla tra {speedups.min():.2f}x e {speedups.max():.2f}x)"
            elif crosses_one:
                phenomenon = "4-ary: il gap si inverte lungo la scala"
            elif abs(slope) < 0.15:
                phenomenon = "4-ary: gap pressoche' costante lungo la scala"
            elif slope > 0:
                phenomenon = "4-ary: gap crescente lungo la scala"
            else:
                phenomenon = "4-ary: gap in diminuzione lungo la scala"

        # Riga aggiuntiva di sintesi per il Pairing heap (stesso principio,
        # ma piu' semplice: qui basta dire se vince, perde, o e' incoerente,
        # visto che il punto centrale del confronto e' gia' il 4-ary sopra).
        if has_pairing:
            pspeed = merged["pairing_speedup"].dropna().values
            if len(pspeed) > 0:
                if (pspeed < 1.0).all():
                    pairing_line = f"Pairing: sempre piu' lento del binary ({pspeed.min():.2f}x-{pspeed.max():.2f}x)"
                elif (pspeed > 1.0).all():
                    pairing_line = f"Pairing: sempre piu' veloce del binary ({pspeed.min():.2f}x-{pspeed.max():.2f}x)"
                else:
                    pairing_line = f"Pairing: talvolta piu' veloce, talvolta piu' lento ({pspeed.min():.2f}x-{pspeed.max():.2f}x)"
                phenomenon = (phenomenon + "  |  " + pairing_line) if phenomenon else pairing_line

    ax.set_xlabel(x_label)
    ax.set_ylabel("Execution time (ms)")
    # Il titolo principale e l'etichetta del fenomeno vivono SOPRA l'area del
    # grafico (suptitle + subtitle), non dentro: dentro, su dataset con legenda
    # ampia o box vicini al bordo, finiva per sovrapporsi alla legenda.
    fig.suptitle(title, fontsize=12.5, y=0.985, wrap=True)
    if phenomenon:
        ax.set_title(phenomenon, fontsize=9.5, color="#555555", style="italic", pad=10, wrap=True)
    ax.grid(True, alpha=0.35)

    ax.legend(loc="upper left")

    # Legenda esplicativa per i box e le etichette di speedup (sotto l'asse x):
    # senza questa nota, un lettore che vede per la prima volta "speedup 1.04x"
    # non sa a colpo d'occhio se e' un rapporto, una percentuale o cos'altro.
    fig.text(
        0.5, 0.005,
        "I box mostrano tempo medio (ms) e speedup = tempo Binary / tempo dell'altra struttura, per 4-ary e "
        "Pairing heap (>1x = piu' veloce del binary, <1x = piu' lento). Le etichette colorate sulle curve "
        "arancione e verde ripetono lo stesso speedup per ogni punto.",
        ha="center", va="bottom", fontsize=7.5, color="#666666", style="italic", wrap=True,
    )

    plt.tight_layout(rect=[0, 0.045, 1, 0.94])
    plt.savefig(RESULTS_DIR / filename, dpi=200)
    plt.close()


def plot_speedup(table: pd.DataFrame, filename: str, title: str) -> None:
    if table.empty:
        return
    plt.figure()  # Evita sovrapposizioni tra i vari grafici a barre
    ax = table.plot(kind="bar", figsize=(10, 5.5),
                     color=[algorithm_colors.get(c, "#777777") for c in table.columns])
    # Etichetta numerica sopra/sotto ogni barra, tranne il binary (baseline, sempre 1.00)
    for container, col in zip(ax.containers, table.columns):
        if col == "Binary heap (lazy)":
            continue
        color = algorithm_colors.get(col, "#333333")
        for bar in container:
            height = bar.get_height()
            if pd.isna(height):
                continue
            ax.annotate(
                f"{height:.2f}", xy=(bar.get_x() + bar.get_width() / 2, height),
                xytext=(0, 3 if height >= 0 else -12), textcoords="offset points",
                ha="center", va="bottom" if height >= 0 else "top",
                fontsize=7.5, color=color, fontweight="bold",
            )
    ax.set_title(title)
    ax.set_xlabel("Dataset")
    ax.set_ylabel("Speedup vs binary")
    ax.axhline(1.0, linestyle="--", color="black", linewidth=1)
    ax.margins(y=0.15)
    plt.xticks(rotation=35, ha="right")
    plt.tight_layout()
    plt.savefig(RESULTS_DIR / filename, dpi=200)
    plt.close()


def load_input_frame() -> pd.DataFrame:
    csv_path = RESULTS_DIR / "benchmark_results.csv"
    if not csv_path.exists():
        raise FileNotFoundError("results/benchmark_results.csv non esiste. Esegui prima il benchmark in C++.")
    if csv_path.stat().st_size == 0:
        raise ValueError("results/benchmark_results.csv è vuoto.")

    data = pd.read_csv(csv_path)
    missing = required_columns - set(data.columns)
    if missing:
        raise ValueError(f"Colonne mancanti nel CSV: {sorted(missing)}")

    data["algorithm_label"] = data["algorithm"].map(lambda value: algorithm_labels.get(value, value))
    data["family"] = data["family"].replace("random_scaling", "rand_scaling")
    return data


def build_metadata(data: pd.DataFrame) -> pd.DataFrame:
    metadata = (
        data.groupby("dataset", as_index=False)
        .agg(
            family=("family", "first"),
            n=("n", "first"),
            attachment=("attachment", "first"),
            directed_edges=("directed_edges", "mean"),
            graphs=("graph_id", "nunique"),
            runs=("run", "nunique"),
        )
    )
    metadata["dataset_label"] = metadata.apply(dataset_label, axis=1)
    metadata["dataset_order"] = metadata.apply(dataset_order_key, axis=1)
    return metadata


def build_summary(data: pd.DataFrame) -> pd.DataFrame:
    metric_columns = ["time_ms", *counter_columns]
    summary_frame = (
        data.groupby(
            ["dataset", "dataset_label", "family", "dataset_order", "n", "attachment", "directed_edges", "algorithm_label"],
            as_index=False,
        )[metric_columns]
        .agg(["mean", "std", "count"])
    )
    summary_frame.columns = ["_".join(col).strip("_") for col in summary_frame.columns]
    return summary_frame.sort_values(["family", "dataset_order", "algorithm_label"])


def export_tables(summary: pd.DataFrame, metadata: pd.DataFrame) -> None:
    save_table(metadata.sort_values(["family", "dataset_order"]), "benchmark_metadata", digits=2)
    summary.to_csv(RESULTS_DIR / "benchmark_summary.csv", index=False)

    save_table(build_pivot(summary, "time_ms_mean"), "benchmark_table_mean")
    save_table(build_pivot(summary, "time_ms_std"), "benchmark_table_std")

    all_families = ["ba_scaling", "ba_density", "rand_scaling", "rand_density", "grid"]
    for family in all_families:
        save_table(build_pivot(summary, "time_ms_mean", family), f"{family}_table_mean")
        save_table(build_pivot(summary, "time_ms_std", family), f"{family}_table_std")

    for counter in counter_columns:
        save_table(build_pivot(summary, f"{counter}_mean"), f"counter_{counter}_mean", digits=2)


def export_speedups(summary: pd.DataFrame) -> list[str]:
    speedup_rows = []
    for dataset_name in summary["dataset"].unique():
        subset = summary[summary["dataset"] == dataset_name]
        binary = subset[subset["algorithm_label"] == "Binary heap (lazy)"]
        if binary.empty:
            continue
        binary_time = binary["time_ms_mean"].iloc[0]
        for _, row in subset.iterrows():
            speedup_rows.append(
                {
                    "dataset": dataset_name,
                    "dataset_label": row["dataset_label"],
                    "family": row["family"],
                    "dataset_order": row["dataset_order"],
                    "algorithm_label": row["algorithm_label"],
                    "speedup_vs_binary": binary_time / row["time_ms_mean"],
                }
            )

    plots_to_open = [
        "ba_scaling_plot.png",
        "ba_density_plot.png",
        "rand_scaling_plot.png",
        "rand_density_plot.png",
        "grid_plot.png",
        "speedup_plot.png",
    ]

    speedup_df = pd.DataFrame(speedup_rows)
    if speedup_df.empty:
        return plots_to_open

    all_families = ["ba_scaling", "ba_density", "rand_scaling", "rand_density", "grid"]
    speedup_df = speedup_df.sort_values(["family", "dataset_order", "algorithm_label"])
    speedup_df.to_csv(RESULTS_DIR / "benchmark_speedup.csv", index=False)

    # CORREZIONE 1: Estrarre l'ordine corretto delle etichette basato su family e dataset_order
    ordered_labels = (
        speedup_df[["dataset_label", "family", "dataset_order"]]
        .drop_duplicates()
        .sort_values(["family", "dataset_order"])["dataset_label"]
        .tolist()
    )

    speedup_table = speedup_df.pivot_table(
        index="dataset_label",
        columns="algorithm_label",
        values="speedup_vs_binary",
        aggfunc="mean",
    )
    speedup_table = speedup_table.reindex(index=ordered_labels, columns=[c for c in algorithm_order if c in speedup_table.columns])
    save_table(speedup_table, "benchmark_speedup")
    plot_speedup(speedup_table, "speedup_plot.png", "Speedup relative to Binary heap (lazy)")

    for family in all_families:
        family_speedup = speedup_df[speedup_df["family"] == family]
        if family_speedup.empty:
            continue
        table = family_speedup.pivot_table(
            index="dataset_label",
            columns="algorithm_label",
            values="speedup_vs_binary",
            aggfunc="mean",
        )
        ordered = family_speedup[["dataset_label", "dataset_order"]].drop_duplicates().sort_values("dataset_order")["dataset_label"].tolist()
        table = table.reindex(index=ordered, columns=[c for c in algorithm_order if c in table.columns])
        
        # CORREZIONE 2: Aggiungere i grafici di sottofamiglia alla coda di apertura automatica
        sub_plot_name = f"{family}_speedup_plot.png"
        plots_to_open.append(sub_plot_name)
        
        save_table(table, f"{family}_speedup")
        plot_speedup(table, sub_plot_name, f"Speedup on {family.replace('_', ' ').title()}")

    return plots_to_open


def generate_plots(summary: pd.DataFrame) -> None:
    plot_line(summary, "ba_scaling", "ba_scaling_plot.png", "Scaling on Barabasi-Albert graphs (attachment a=4 fixed)", "n", "Number of nodes")
    plot_line(summary, "ba_density", "ba_density_plot.png", "Effect of Barabasi-Albert attachment (n=10k fixed)", "attachment", "Attachment parameter")
    plot_line(summary, "rand_scaling", "rand_scaling_plot.png", "Scaling on Random graphs (Erdos-Renyi, m=5n fixed ratio)", "n", "Number of nodes")
    plot_line(summary, "rand_density", "rand_density_plot.png", "Effect of Edge Density (n=10k fixed)", "directed_edges", "Number of Directed Edges")
    plot_line(summary, "grid", "grid_plot.png", "Scaling on 2D Grid Graphs (square, rows=cols)", "n", "Total nodes (R x C)")


def open_generated_plots(plots_to_open: list[str]) -> None:
    print("\n--- Apertura automatica dei grafici rilevati ---")
    current_os = platform.system()

    # Rimuoviamo duplicati preservando l'ordine
    unique_plots = list(dict.fromkeys(plots_to_open))

    for plot_name in unique_plots:
        plot_path = RESULTS_DIR / plot_name
        if plot_path.exists():
            try:
                if current_os == "Windows":
                    os.startfile(plot_path)
                elif current_os == "Darwin":  # macOS
                    subprocess.run(["open", str(plot_path)], check=True)
                else:  # Linux / MSYS2 X11
                    subprocess.run(["xdg-open", str(plot_path)], check=True)
                print(f"  [OK] Aperto: {plot_name}")
            except Exception:
                print(f"  [Generato] {plot_name} (salvato in results/, impossibile aprire automaticamente)")
        else:
            # Rimosso il messaggio di "Assente" per i grafici di linee non generati 
            # se mancano particolari categorie di dati nel CSV, pulendo l'output.
            pass
    print("------------------------------------------------")


def main() -> None:
    data = load_input_frame()
    metadata = build_metadata(data)
    data = data.merge(metadata[["dataset", "dataset_label", "dataset_order"]], on="dataset", how="left")
    summary = build_summary(data)

    export_tables(summary, metadata)
    plots_to_open = export_speedups(summary)
    generate_plots(summary)
    print("Analisi completata con successo! Tabelle e grafici esportati in results/.")
    open_generated_plots(plots_to_open)


if __name__ == "__main__":
    main()