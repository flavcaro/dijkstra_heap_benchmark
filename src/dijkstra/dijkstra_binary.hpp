#pragma once

#include "graph/graph.hpp"

#include <cstddef>
#include <vector>
#include <queue>
#include <limits>
#include <stdexcept>
#include <functional>

/*
    Risultato dell'algoritmo di Dijkstra.

    dist[v]   -> distanza minima dalla sorgente al nodo v
    parent[v] -> predecessore di v nel cammino minimo
*/
struct DijkstraResult {
    std::vector<double> dist;
    std::vector<int> parent;
};

struct DijkstraStats {
    //contatori utili per analizzare le prestazioni dell'algoritmo
    std::size_t pq_pushes = 0;
    std::size_t pq_pops = 0;
    std::size_t decrease_key_calls = 0;
    //tentativi di rilassamento degli archi
    std::size_t edge_relax_attempts = 0;
    //rilassamenti riusciti
    std::size_t successful_relaxations = 0;
    //nodi scartati per essere obsoleti (lazy deletion)
    std::size_t stale_entries_discarded = 0;
    //nodi finalizzati
    std::size_t settled_nodes = 0;
};

// Implementazione "lazy" di Dijkstra con binary heap
inline DijkstraResult dijkstra_binary_heap_lazy(const Graph& g, int source, DijkstraStats* stats = nullptr) {
    const int n = (int)g.size();

    if (source < 0 || source >= n) {
        throw std::out_of_range("Invalid source node");
    }
    

    const double INF = std::numeric_limits<double>::infinity();

    //inizializza distanze a infinito e predecessori a -1
    std::vector<double> dist(n, INF);
    std::vector<int> parent(n, -1);

    if (stats) {
        *stats = {};
    }
    
    //creazione priority queue come min-heap
    //memorizza coppie (distanza, nodo)
    using PQItem = std::pair<double, int>; 
    //PQItem-> tipo degli elementi che metto in coda
    //std::vector<PQItem> -> struttura interna usata per memorizzare gli elementi
    //std::greater<PQItem> -> ordine di estrazione
    std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;

    dist[source] = 0.0;
    pq.push({0.0, source});
    if (stats) {
        ++stats->pq_pushes;
    }

    //ciclo principale dell'algoritmo
    //estrazione del nodo con distanza minima dalla priority queue finche non è vuota
    while (!pq.empty()) {
        auto [du, u] = pq.top();
        pq.pop();
        if (stats) {
            ++stats->pq_pops;
        }

        // Lazy deletion: scarta entry obsolete
        // Se la distanza estratta è maggiore della distanza attuale, significa che è un entry obsoleta
        if (du > dist[u]) {
            if (stats) {
                ++stats->stale_entries_discarded;
            }
            continue;
        }

        if (stats) {
            ++stats->settled_nodes;
        }

        //rilassamento degli archi uscenti da u
        //per vedere se possiamo migliorare la distanza di un nodo v adiacente a u
        for (const auto& e : g[u]) {
        
            int v = e.target;
            if (stats) {
                ++stats->edge_relax_attempts;
            }
            //quanto costerebbe raggiungere v passando per u
            double nd = dist[u] + e.weight;

            if (nd < dist[v]) {
                if (stats) {
                    ++stats->successful_relaxations;
                }
                dist[v] = nd;
                parent[v] = u;
                pq.push({nd, v});
                if (stats) {
                    ++stats->pq_pushes;
                }
            }
        }
    }

    return {dist, parent};
}