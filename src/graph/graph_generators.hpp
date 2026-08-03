#pragma once

#include "graph/graph.hpp"
#include <random>
#include <algorithm>
#include <stdexcept>


// Genera un grafo casuale Erdős-Rényi (G(V, M)) con pesi uniformi e casuali sugli archi
//riceve n nodi e m archi, e un seed per la generazione casuale
inline Graph random_graph(int n, int m, unsigned int seed) {
    if (n <= 0) throw std::invalid_argument("Number of nodes must be positive");
    
    Graph g(static_cast<size_t>(n));
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> weight_dist(1, 100);
    //tetto massimo di archi senza duplicati e senza self loop
    //perchè è diretto e ogni coppia ordinata (u,v) è un arco distinto
    std::uniform_int_distribution<int> node_dist(0, n - 1);

    int edges_created = 0;
    //calcola un  num di archi massimo possibile senza duplicati e senza self loop
    long long max_edges = static_cast<long long>(n) * (n - 1);
    int target_edges = static_cast<int>(std::min(static_cast<long long>(m), max_edges));

    //estrae coppie di nodi u,v pseudo-casuali (Marsenne Twister) finché non ha creato il numero desiderato di archi
    //questo approccio degrada per m sempre più grandi vicini a max_edge
    //perchè la probabilità di estrarre una coppia già presente aumenta
    while (edges_created < target_edges) {
        int u = node_dist(rng);
        int v = node_dist(rng);

        if (u != v) {
            // Controlla se l'arco (u, v) esiste già per evitare duplicati
            //altrimenti scorre la lista di adiacenza di u per vedere se v è già presente
            //se non esiste lo inserisce con un peso casuale tra 1 e 100
            auto it = std::find_if(g[u].begin(), g[u].end(), [v](const Edge& e) {
                return e.target == v;
            });

            if (it == g[u].end()) {
                double w = weight_dist(rng);
                g[u].push_back(Edge{v, w});
                edges_created++;
            }
        }
    }
    return g;
}

// Genera un grafo Scale-Free usando il modello di Barabási-Albert
//riceve n e a ttachment, e un seed per la generazione casuale
inline Graph barabasi_albert_graph(int n, int attachment, unsigned int seed) {
    if (n <= 0 || attachment <= 0 || attachment >= n) {
        throw std::invalid_argument("Invalid parameters for Barabasi-Albert graph");
    }

    Graph g(static_cast<size_t>(n));
    //Marsenne Twister pseudo-random
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> weight_dist(1, 100);

    std::vector<int> degrees(static_cast<size_t>(n), 0);
    //ogni volta che un nodo aumenta il suo grado (gli viene associato un arco)
    // viene aggiunto al vettore repeated_nodes. Questo permette di selezionare nodi con probabilità proporzionale al loro grado
    std::vector<int> repeated_nodes;

    //prende i primi nodi (fino al valore di attachment) e li collega tra loro in modo completo
    for (int i = 0; i < attachment; ++i) {
        for (int j = i + 1; j < attachment; ++j) {
            double w1 = weight_dist(rng);
            add_undirected_edge(g, i, j, w1);   // arco in entrambe le direzioni
            degrees[i]++;
            degrees[j]++;
            repeated_nodes.push_back(i);
            repeated_nodes.push_back(j);
        }
    }

    //per ogni nuovo nodo che entra (source) bisogna scegliere a quali nodi esistenti (target) collegarlo
    //deve fare un numero di collegamenti pari al parametro attachment
    for (int source = attachment; source < n; ++source) {
        std::vector<int> targets;
        // finché non ha scelto abbastanza target (pari al valore di attachment)
        // seleziona un nodo esistente in modo casuale (con probabilità proporzionale al grado)
        while (static_cast<int>(targets.size()) < attachment) {
            std::uniform_int_distribution<size_t> dist(0, repeated_nodes.size() - 1);
            int target = repeated_nodes[dist(rng)];

            // Assicurati che il target non sia lo stesso del source e che non sia già stato scelto
            if (target != source && std::find(targets.begin(), targets.end(), target) == targets.end()) {
                targets.push_back(target);
            }
        }

        for (int target : targets) {
            double w = weight_dist(rng);
            add_undirected_edge(g, source, target, w);   // arco in entrambe le direzioni
            degrees[source]++;
            degrees[target]++;
            repeated_nodes.push_back(source);
            repeated_nodes.push_back(target);
        }
    }

    return g;
}

// Genera un grafo a griglia bidimensionale (Grid Graph) RighexColonne
//Ma la struttura dati (Graph) in memoria è un vettore piatto a una sola dimensione, bisogna quindi
// "appiattire" le coordinate bidimensionali (i, j) in un unico indice lineare -> get_node_id
inline Graph grid_graph(int r, int c, unsigned int seed = 1337) {
    if (r <= 0 || c <= 0) throw std::invalid_argument("Grid dimensions must be positive");

    int n = r * c;
    Graph g(static_cast<size_t>(n));
    
    // Seed configurabile per poter campionare piu istanze in benchmark.
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> weight_dist(1.0, 100.0);

    //get_node_id prende la riga corrente i e la colonna j e calcola l'ID univoco del nodo nel vettore.
    //Esempio: Se abbiamo una griglia con 4 colonne (c = 4), il nodo alla riga 2, colonna 1 avrà ID: 2 * 4 + 1 = 9.
    auto get_node_id = [c](int i, int j) { return i * c + j; };

    //Anziché guardare in tutte e 4 le direzioni, per evitare di inserire un arco due volte
    //si scorre la griglia solo in avanti (Destra e Basso)
    for (int i = 0; i < r; ++i) {
        for (int j = 0; j < c; ++j) {
            int u = get_node_id(i, j);

            // Vicino Destro
            //controlla se siamo sull'ultimo nodo di destra della griglia
            //se c'è ancora spazio a destra crea un secondo arco bidirezionale
            if (j + 1 < c) {
                int v = get_node_id(i, j + 1);
                g[u].push_back(Edge{v, weight_dist(rng)});
                g[v].push_back(Edge{u, weight_dist(rng)});
            }
            // Vicino Basso
            if (i + 1 < r) {
                int v = get_node_id(i + 1, j);
                g[u].push_back(Edge{v, weight_dist(rng)});
                g[v].push_back(Edge{u, weight_dist(rng)});
            }
        }
    }
    return g;
}