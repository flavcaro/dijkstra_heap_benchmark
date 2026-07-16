import math
import os
from pathlib import Path
import platform
import subprocess

import matplotlib
matplotlib.use("Agg")  # Genera i grafici in background senza bloccare il ciclo
import matplotlib.pyplot as plt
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


def plot_line(summary: pd.DataFrame, family: str, filename: str, title: str, x_col: str, x_label: str) -> None:
    data = summary[summary["family"] == family].copy().sort_values(x_col)
    if data.empty:
        return
    plt.figure(figsize=(8, 5))
    for algorithm in algorithm_order:
        group = data[data["algorithm_label"] == algorithm].sort_values(x_col)
        if not group.empty:
            plt.plot(group[x_col], group["time_ms_mean"], marker="o", label=algorithm)
    plt.xlabel(x_label)
    plt.ylabel("Execution time (ms)")
    plt.title(title)
    plt.grid(True, alpha=0.35)
    plt.legend()
    plt.tight_layout()
    plt.savefig(RESULTS_DIR / filename, dpi=200)
    plt.close()


def plot_speedup(table: pd.DataFrame, filename: str, title: str) -> None:
    if table.empty:
        return
    plt.figure() # Evita sovrapposizioni tra i vari grafici a barre
    ax = table.plot(kind="bar", figsize=(10, 5))
    ax.set_title(title)
    ax.set_xlabel("Dataset")
    ax.set_ylabel("Speedup vs binary")
    ax.axhline(1.0, linestyle="--", color="black", linewidth=1)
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
    plot_line(summary, "ba_scaling", "ba_scaling_plot.png", "Scaling on Barabasi-Albert graphs", "n", "Number of nodes")
    plot_line(summary, "ba_density", "ba_density_plot.png", "Effect of Barabasi-Albert attachment", "attachment", "Attachment parameter")
    plot_line(summary, "rand_scaling", "rand_scaling_plot.png", "Scaling on Random graphs (Erdos-Renyi)", "n", "Number of nodes")
    plot_line(summary, "rand_density", "rand_density_plot.png", "Effect of Edge Density (Fixed V=10k)", "directed_edges", "Number of Directed Edges")
    plot_line(summary, "grid", "grid_plot.png", "Scaling on 2D Grid Graphs", "n", "Total nodes (R x C)")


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