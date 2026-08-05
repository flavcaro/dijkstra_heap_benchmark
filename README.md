# Dijkstra Heap Benchmark

Questo progetto confronta sperimentalmente tre implementazioni di code di priorità per l'algoritmo di Dijkstra:

- binary heap con eliminazione ritardata (lazy deletion)
- 4-ary heap
- pairing heap

Il benchmark considera grafi Barabasi-Albert, Erdős-Rényi ed istanze di griglia 2D.

## Struttura del progetto

```text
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
│   └── benchmark.cpp              # Eseguibile principale -> results/benchmark_results.csv
├── tests/
│   ├── test_dary.cpp              # Confronto puntuale binary vs 4-ary heap
│   ├── test_pairing.cpp           # Confronto puntuale binary vs pairing heap
│   └── test_heap_pilot.cpp        # Stress test su sequenze casuali di insert/decrease-key/pop
├── scripts/
│   └── make_table.py              # Genera tabelle e grafici a partire dal CSV
└── results/                       # Output generato (CSV, tabelle, grafici)
```

## Compilazione ed esecuzione

Per ottenere tempi di esecuzione realistici, è consigliato compilare in modalità Release, così da attivare ottimizzazioni come `-O3`.

### Opzione A: CMake (consigliata)

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
```

Esegui la suite di test:

```bash
ctest --output-on-failure
```

Oppure esegui i singoli test manualmente:

```bash
./test_dary
./test_pairing
./test_heap_pilot 50000 20000 15000 15000 42
```

### Opzione B: compilazione manuale (g++ su MSYS2 UCRT64)

```bash
g++ -O3 -std=c++17 -Isrc tests/test_heap_pilot.cpp -o test_heap_pilot.exe
g++ -O3 -std=c++17 -Isrc tests/test_dary.cpp -o test_dary.exe
g++ -O3 -std=c++17 -Isrc tests/test_pairing.cpp -o test_pairing.exe
g++ -O3 -std=c++17 -Isrc src/benchmark.cpp -o benchmark.exe
```

## Eseguire il benchmark e analizzare i dati

Il benchmark e lo script Python utilizzano percorsi relativi alla cartella `results/`. Per questo motivo, esegui i comandi sempre dalla root del progetto, non da `build/` o `scripts/`.

```bash
./build/benchmark.exe
# oppure: ./benchmark.exe se hai compilato manualmente
```

Per elaborare i dati grezzi e generare tabelle formattate:

```bash
python scripts/make_table.py
```

## Famiglie di grafi considerate

Il benchmark valuta le prestazioni delle strutture su 5 scenari principali:

| Famiglia | Cosa varia | Punti |
|----------|------------|-------|
| `ba_scaling` | numero di nodi, con Barabasi-Albert e parametro `a = 4` fisso | 5 |
| `ba_density` | densità di attachement, con $n = 10000$ fisso | 4 |
| `rand_scaling` | numero di nodi, con Erdős-Rényi | 5 |
| `rand_density` | numero di archi, con $n = 10000$ fisso | 4 |
| `grid` | lato della griglia, da $50 \times 50$ a $300 \times 300$ | 5 |

## Output generati in results/

Lo script di elaborazione produce file utili sia per analisi successive sia per la stesura di report:

- `.csv`: dati grezzi, ideali per ulteriori elaborazioni o grafici personalizzati
- `.md`: tabelle formattate in Markdown, pronte da copiare nel report finale
- `*_table_std`: tabelle delle deviazioni standard, utili per valutare stabilità e varianza dei tempi
- `counter_*_mean`: metriche interne delle strutture dati, come numero di confronti ed exchange, utili per capire il comportamento delle code oltre al solo tempo di CPU