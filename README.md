# Dijkstra Heap Benchmark

Confronto sperimentale tra tre implementazioni di coda di priorita per
l'algoritmo di Dijkstra: binary heap (lazy deletion), 4-ary heap e pairing
heap, su grafi Barabasi-Albert, Erdos-Renyi e griglie 2D.

## Struttura del progetto

```
.
├── CMakeLists.txt
├── src/
│   ├── graph/
│   │   ├── graph.hpp               # Struttura del grafo e funzioni base
│   │   └── graph_generators.hpp    # Generatori: random, Barabasi-Albert, grid
│   ├── dijkstra/
│   │   ├── d_ary_heap.hpp          # Min-heap d-ario con decrease-key
│   │   ├── pairing_heap.hpp        # Pairing heap con decrease-key
│   │   ├── dijkstra_binary.hpp     # Dijkstra con std::priority_queue (lazy)
│   │   ├── dijkstra_dary.hpp       # Dijkstra con DAryHeap
│   │   └── dijkstra_pairing.hpp    # Dijkstra con PairingHeap
│   └── benchmark.cpp                # Eseguibile principale -> results/benchmark_results.csv
├── tests/
│   ├── test_dary.cpp                # Confronto puntuale binary vs 4-ary heap
│   ├── test_pairing.cpp             # Confronto puntuale binary vs pairing heap
│   └── test_heap_pilot.cpp          # Stress test: sequenza casuale di
│                                     # insert/decrease-key/pop confrontata
│                                     # con una coda di riferimento O(n)
├── scripts/
│   └── make_table.py                # Genera tabelle/grafici in results/ dal CSV
└── results/                          # Output generato (CSV, tabelle, grafici)
```

## Perche i test "non funzionavano"

Il codice di `tests/test_dary.cpp`, `tests/test_pairing.cpp` e
`tests/test_heap_pilot.cpp` era gia corretto: il problema era solo che gli
header vanno inclusi come `"graph/graph.hpp"` e
`"dijkstra/dijkstra_binary.hpp"`, quindi serve la cartella `src/` (che
contiene le due sottocartelle `graph/` e `dijkstra/`) passata al compilatore
con `-I src` (o, con CMake, `include_directories`). Con la struttura sopra e
il `CMakeLists.txt` incluso, tutto compila ed esegue senza modifiche al
codice.

## Build

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
```

`CMAKE_BUILD_TYPE=Release` (-O2) e importante: senza ottimizzazioni i tempi
misurati dal benchmark non sono realistici e diventano molto piu lenti.

## Eseguire i test delle strutture dati

```bash
ctest --output-on-failure        # esegue tutti e 3 i test
./build/test_dary                # oppure singolarmente
./build/test_pairing
./build/test_heap_pilot
```

## Eseguire il benchmark ed esportare i risultati

Sia `benchmark` sia `scripts/make_table.py` usano il percorso relativo
`results/...`, quindi vanno lanciati **dalla root del progetto** (non da
dentro `build/` o `scripts/`):

```bash
./build/benchmark                  # genera results/benchmark_results.csv
python3 scripts/make_table.py      # genera tabelle (csv+md) e grafici in results/
```

## Famiglie di grafi testate

| Famiglia       | Cosa varia                          | Punti |
|----------------|--------------------------------------|-------|
| `ba_scaling`   | nodi (Barabasi-Albert, a=4 fisso)    | 5     |
| `ba_density`   | attachment (n=10000 fisso)           | 4     |
| `rand_scaling` | nodi (Erdos-Renyi)                    | 5     |
| `rand_density` | numero di archi (n=10000 fisso)      | 4     |
| `grid`         | lato della griglia (50x50 -> 300x300) | 5     |

La famiglia `grid` e stata portata da 3 a 5 punti per essere allineata alle
altre famiglie di scaling (stesso numero di grafi/run, stesso ordine di
grandezza di nodi in cima alla scala).

## Output in `results/`

Per ogni tabella vengono generati solo `.csv` (dato grezzo) e `.md`
(per il report) — il `.txt` ridondante e stato rimosso. Vengono mantenute
sia le tabelle di deviazione standard (`*_table_std`) sia le tabelle sui
contatori interni (`counter_*_mean`, utili per capire *perche* un'euristica
e piu veloce, non solo *quanto*).
