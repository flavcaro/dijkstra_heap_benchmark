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

## Compilazione ed Esecuzione

Scegli il metodo di compilazione preferito a seconda del tuo ambiente.

Opzione A: Usando CMake (Consigliato)
Assicurati di compilare in modalità Release per abilitare le ottimizzazioni del compilatore (-O3), indispensabili per ottenere tempi di esecuzione realistici nei benchmark.

Bash
# 1. Configura e compila il progetto
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j

# 2. Esegui la suite di test automatizzata
ctest --output-on-failure

# 3. Oppure esegui i singoli test manualmente
./test_dary
./test_pairing
./test_heap_pilot 50000 20000 15000 15000 42
Opzione B: Compilazione Manuale (g++ su MSYS2 UCRT64)
Se preferisci non usare CMake, posizionati nella root del progetto e lancia i singoli comandi di compilazione:

Bash
# Compila i test e il benchmark abilitando l'ottimizzazione -O3
g++ -O3 -std=c++17 -Isrc tests/test_heap_pilot.cpp -o test_heap_pilot.exe
g++ -O3 -std=c++17 -Isrc tests/test_dary.cpp -o test_dary.exe
g++ -O3 -std=c++17 -Isrc tests/test_pairing.cpp -o test_pairing.exe
g++ -O3 -std=c++17 -Isrc src/benchmark.cpp -o benchmark.exe


## Eseguire il benchmark ed analizzare i dati

Sia l'eseguibile del benchmark sia lo script Python usano percorsi relativi riferiti alla cartella results/. Esegui sempre i comandi dalla root del progetto (non da dentro build/ o scripts/).

Bash
# 1. Genera il file di dati grezzi (results/benchmark_results.csv)
./build/benchmark.exe   # (oppure ./benchmark.exe se hai compilato manualmente)

# 2. Elabora i dati e genera tabelle formattate e grafici
python scripts/make_table.py

## Famiglie di grafi generate nel Benchmark
Il benchmark valuta le prestazioni delle code variando la densità e la dimensione dei grafi su 5 scenari principali:

| Famiglia       | Cosa varia                          | Punti |
|----------------|--------------------------------------|-------|
| `ba_scaling`   | nodi (Barabasi-Albert, a=4 fisso)    | 5     |
| `ba_density`   | attachment (n=10000 fisso)           | 4     |
| `rand_scaling` | nodi (Erdos-Renyi)                    | 5     |
| `rand_density` | numero di archi (n=10000 fisso)      | 4     |
| `grid`         | lato della griglia (50x50 -> 300x300) | 5     |



## Output e report generati in results/

I risultati prodotti dallo script di elaborazione non contengono file di testo ridondanti, ma si concentrano su formati utili alla stesura di report e documentazione:

.csv: Dati grezzi ideali per ulteriori elaborazioni esterne o grafici personalizzati.

.md: Tabelle formattate in Markdown pronte per essere copiate nel report finale.

Tabelle delle Deviazioni Standard (*_table_std): Per analizzare la stabilità e la varianza dei tempi di esecuzione.

Tabelle dei Contatori Interni (counter_*_mean): Registrano metriche architetturali delle strutture dati (es. numero effettivo di confronti ed exchange). Fondamentali per comprendere perché un heap si comporta meglio di un altro al di là del semplice tempo di CPU.