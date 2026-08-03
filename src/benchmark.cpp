#include "graph/graph_generators.hpp"
#include "dijkstra/dijkstra_binary.hpp"
#include "dijkstra/dijkstra_pairing.hpp"
#include "dijkstra/dijkstra_dary.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm> 

//Genera i grafi, esegue le tre versioni di Dijkstra e misura i tempi scrivendo in un file CSV


// Definiamo i casi sperimentali per il benchmark
struct BenchmarkCase {
    std::string family;
    std::string dataset_name;
    int n;
    int attachment;
    int base_seed;
    int source;
};

//Etichetta che dice "che tipo di grafo genero per questo caso di benchmark"
enum class CaseType {
    BarabasiAlbert,
    Random,
    Grid
};

//Configurazione grezza, contiene tuttii parametri per generare il grafo e per eseguire Dijkstra
struct ExtendedCase {
    CaseType type;
    std::string family;
    std::string dataset_name;
    int n = 0;
    int m = 0;
    int attachment = 0;
    int rows = 0;
    int cols = 0;
    int base_seed;
    int source;
};

//conta quanti archi tot ha il grafo, sommando la dimensione di ogni lista di adiacenza
//serve per il log e per il CSV
static std::size_t directed_edge_count(const Graph& g) {
    std::size_t edges = 0;
    for (const auto& adj : g) {
        edges += adj.size();
    }
    return edges;
}

//template -> funziona per qualsiasi funzione di Dijkstra gli viene passata come parametro (binary, pairing, d-ary)
// Funzione per eseguire l'algoritmo di Dijkstra e registrare i risultati nel CSV
//usa chrono per il tempo e raccoglie i contatoti statistici da DijkstraStats
template <typename Solver>
void run_algorithm(std::ofstream& csv,
                   const BenchmarkCase& test,
                   const Graph& g,
                   const std::string& algorithm,
                   int graph_id,
                   int seed,
                   int runs,
                   //Solver&& significa "accetto qualsiasi cosa che si comporta come una funzione di Dijkstra"
                   Solver&& solver) {
    const std::size_t edge_count = directed_edge_count(g);

    for (int run = 1; run <= runs; ++run) {
        DijkstraStats stats;

        //cronometra la chiamata dell'algoritmo di Dijkstra e raccoglie le statistiche
        auto start = std::chrono::steady_clock::now();
        DijkstraResult result = solver(g, test.source, &stats);
        auto end = std::chrono::steady_clock::now();

        //tempo di esecuzione in millisecondi e distanza dell'ultimo nodo raggiunto (o -1 se non raggiunto)
        double time_ms = std::chrono::duration<double, std::milli>(end - start).count();
        double dist_last = result.dist.empty() ? -1.0 : result.dist.back();

        //pq_pushes / pq_pops: Quanti elementi sono stati inseriti e rimossi dalla coda di priorità
        //decrease_key_calls: Quante volte è stata chiamata la funzione di aggiornamento della priorità
        //edge_relax_attempts: Quante volte è stato tentato di rilassare un arco
        //successful_relaxations: Quante volte il rilassamento ha avuto successo
        //stale_entries_discarded: Quante volte sono stati scartati elementi obsoleti dalla coda di priorità
        //settled_nodes: Quanti nodi sono stati definitivamente chiusi (raggiunti con il cammino minimo definitivo)
        csv << test.family << ","
            << test.dataset_name << ","
            << graph_id << ","
            << g.size() << ","
            << edge_count << ","
            << test.attachment << ","
            << seed << ","
            << algorithm << ","
            << run << ","
            << time_ms << ","
            << dist_last << ","

            << stats.pq_pushes << ","
            << stats.pq_pops << ","
            << stats.decrease_key_calls << ","
            << stats.edge_relax_attempts << ","
            << stats.successful_relaxations << ","
            << stats.stale_entries_discarded << ","
            << stats.settled_nodes << "\n";

        std::cout << "  [graph " << graph_id
                  << "][" << algorithm << "][run " << run << "] time = "
                  << time_ms << " ms"
                  << " | pushes=" << stats.pq_pushes
                  << " pops=" << stats.pq_pops
                  << " decrease=" << stats.decrease_key_calls
                  << " relax=" << stats.edge_relax_attempts
                  << " success=" << stats.successful_relaxations
                  << " stale=" << stats.stale_entries_discarded
                  << " settled=" << stats.settled_nodes
                  << "\n";
    }
}

int main() {
    // Numero di esecuzioni per ogni algoritmo e sullo stesso identico grafo
    const int runs = 3;
    //genera 10 grafi diversi per ogni configurazione di benchmark (stesso n, stesso attachment, ma seed diverso)
    const int graphs_per_case = 10;

    std::filesystem::create_directories("results");

    //definisce tutti i casi sperimentali da eseguire, con parametri per generare i grafi e per Dijkstra
    std::vector<ExtendedCase> cases = {
        // FAMIGLIA 1: BARABASI-ALBERT SCALING
        {CaseType::BarabasiAlbert, "ba_scaling", "ba_scaling_n1000_a4", 1000, 0, 4, 0, 0, 1001, 0},
        {CaseType::BarabasiAlbert, "ba_scaling", "ba_scaling_n2000_a4", 2000, 0, 4, 0, 0, 2001, 0},
        {CaseType::BarabasiAlbert, "ba_scaling", "ba_scaling_n4000_a4", 4000, 0, 4, 0, 0, 4001, 0},
        {CaseType::BarabasiAlbert, "ba_scaling", "ba_scaling_n8000_a4", 8000, 0, 4, 0, 0, 8001, 0},
        {CaseType::BarabasiAlbert, "ba_scaling", "ba_scaling_n16000_a4", 16000, 0, 4, 0, 0, 16001, 0},

        // FAMIGLIA 2: BARABASI-ALBERT DENSITY (n fisso, attachment crescente)
        {CaseType::BarabasiAlbert, "ba_density", "ba_density_n10000_a2", 10000, 0, 2, 0, 0, 21001, 0},
        {CaseType::BarabasiAlbert, "ba_density", "ba_density_n10000_a4", 10000, 0, 4, 0, 0, 41001, 0},
        {CaseType::BarabasiAlbert, "ba_density", "ba_density_n10000_a8", 10000, 0, 8, 0, 0, 81001, 0},
        {CaseType::BarabasiAlbert, "ba_density", "ba_density_n10000_a16", 10000, 0, 16, 0, 0, 161001, 0},

        // FAMIGLIA 3: RANDOM ERDOS-RENYI SCALING
        {CaseType::Random, "rand_scaling", "rand_scale_n1000", 1000, 5000, 0, 0, 0, 101, 0},
        {CaseType::Random, "rand_scaling", "rand_scale_n5000", 5000, 25000, 0, 0, 0, 501, 0},
        {CaseType::Random, "rand_scaling", "rand_scale_n10000", 10000, 50000, 0, 0, 0, 1001, 0},
        {CaseType::Random, "rand_scaling", "rand_scale_n20000", 20000, 100000, 0, 0, 0, 2001, 0},
        {CaseType::Random, "rand_scaling", "rand_scale_n50000", 50000, 250000, 0, 0, 0, 5001, 0},

        // FAMIGLIA 4: RANDOM ERDOS-RENYI DENSITY
        {CaseType::Random, "rand_density", "rand_dens_m20000", 10000, 20000, 0, 0, 0, 3001, 0},
        {CaseType::Random, "rand_density", "rand_dens_m50000", 10000, 50000, 0, 0, 0, 5001, 0},
        {CaseType::Random, "rand_density", "rand_dens_m100000", 10000, 100000, 0, 0, 0, 7001, 0},
        {CaseType::Random, "rand_density", "rand_dens_m200000", 10000, 200000, 0, 0, 0, 9001, 0},

        // FAMIGLIA 5: GRID (5 punti, come le altre famiglie di scaling)
        {CaseType::Grid, "grid", "grid_250x250", 0, 0, 0, 250, 250, 11001, 0},
        {CaseType::Grid, "grid", "grid_500x500", 0, 0, 0, 500, 500, 12001, 0},
        {CaseType::Grid, "grid", "grid_750x750", 0, 0, 0, 750, 750, 13001, 0},
        {CaseType::Grid, "grid", "grid_1000x1000", 0, 0, 0, 1000, 1000, 14001, 0},
        {CaseType::Grid, "grid", "grid_1150x1150", 0, 0, 0, 1150, 1150, 15001, 0}
    };

    //apre il CSV e scrive l'intestazione con tutte le colonne
    std::ofstream csv("results/benchmark_results.csv");
    if (!csv) {
        std::cerr << "Cannot open results/benchmark_results.csv\n";
        return 1;
    }

    csv << "family,dataset,graph_id,n,directed_edges,attachment,seed,algorithm,run,time_ms,distance_to_last"
        << ",pq_pushes,pq_pops,decrease_key_calls,edge_relax_attempts,successful_relaxations"
        << ",stale_entries_discarded,settled_nodes\n";

    //per ogni famiglia di grafi e dimensioni:
    for (const auto& test : cases) {
        const int actual_graphs = graphs_per_case;

        std::cout << "\n==================================================\n"
                  << "Processing case: " << test.dataset_name << " (Family: " << test.family << ")\n"
                  << "==================================================\n";

        //10 grafi diversi per ogni configurazione di benchmark (stesso n, stesso attachment, ma seed diverso)
        for (int graph_id = 1; graph_id <= actual_graphs; ++graph_id) {
            //calcola un seed diverso
            int seed = test.base_seed + graph_id - 1;
            Graph g;

            if (test.type == CaseType::BarabasiAlbert) {
                std::cout << "Generating BA graph " << graph_id << "/" << actual_graphs
                          << " (n=" << test.n << ", a=" << test.attachment
                          << ", seed=" << seed << ")...\n";
                g = barabasi_albert_graph(test.n, test.attachment, seed);
            } else if (test.type == CaseType::Random) {
                std::cout << "Generating random graph " << graph_id << "/" << actual_graphs
                          << " (n=" << test.n << ", m=" << test.m
                          << ", seed=" << seed << ")...\n";
                g = random_graph(test.n, test.m, seed);
            } else {
                std::cout << "Generating grid graph " << graph_id << "/" << actual_graphs
                          << " (" << test.rows << "x" << test.cols
                          << ", seed=" << seed << ")...\n";
                g = grid_graph(test.rows, test.cols, seed);
            }

            std::cout << "  Graph ready: nodes=" << g.size()
                      << " directed_edges=" << directed_edge_count(g) << "\n";

            // Creazione del record standard
            const int n_value = test.type == CaseType::Grid ? test.rows * test.cols : test.n;
            BenchmarkCase core_case{test.family, test.dataset_name, n_value, test.attachment, test.base_seed, test.source};

            //SCELTA DINAMICA DELLA SORGENTE OTTIMALE (MAX OUT-DEGREE)
            //invece di far partire Dijkstra sempre dal nodo 0 (che potrebbe essere isolato o con pochi collegamenti)
            //cerca il nodo HUB, quello con più collegamenti in uscita, e lo si usa come sorgente per Dijkstra
            //in questo modo l'algoritmo è costretto a esplorare più archi e a fare più operazioni sulla coda di priorità, rendendo il benchmark più significativo
            int best_source = 0;
            std::size_t max_out_degree = 0;
            for (std::size_t i = 0; i < g.size(); ++i) {
                if (g[i].size() > max_out_degree) {
                    max_out_degree = g[i].size();
                    best_source = static_cast<int>(i);
                }
            }
            core_case.source = best_source; // Aggiorna la sorgente con il vero hub del grafo

            run_algorithm(csv, core_case, g, "binary_heap_lazy", graph_id, seed, runs, dijkstra_binary_heap_lazy);
            run_algorithm(csv, core_case, g, "pairing_heap", graph_id, seed, runs, dijkstra_pairing_heap);
            run_algorithm(csv, core_case, g, "dary_heap", graph_id, seed, runs, dijkstra_dary_heap);
        }
    }

    std::cout << "\nBenchmark completed. Results written to results/benchmark_results.csv\n";
    return 0;
}