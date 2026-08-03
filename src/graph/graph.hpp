//impedisce che questo file header venga incluso più di una volta nello stesso file sorgente
#pragma once

#include <vector>
#include <stdexcept>

// Arco del grafo
struct Edge {
    int target; // Nodo di destinazione
    double weight; // Peso dell'arco ('w')
};

//Grafo rapppresentato come un vettore di vettori di archi
//dove ogni vettore rappresenta la lista di adiacenza di un nodo
//l'indice del vettore esterno rappresenta l'ID del nodo sorgente
//il vettore interno contiene gli archi uscenti dal nodo sorgente (lista di adicenza)
using Graph = std::vector<std::vector<Edge>>;

//Creazione grafo con n nodi (n cassetti vuoti senza archi)
//ogni elemento è una lista vuota di archi  
inline Graph make_graph(int n) {
    if (n < 0) {
        throw std::invalid_argument("Number of nodes cannot be negative");
    }
    return Graph(static_cast<size_t>(n));
}

// Aggiunge un arco diretto dal nodo u al nodo v con peso w
inline void add_directed_edge(Graph& g, int u, int v, double w) {
    if (u < 0 || v < 0 || u >= static_cast<int>(g.size()) || v >= static_cast<int>(g.size())) {
        throw std::out_of_range("Invalid node index");
    }
    if (w < 0) {
        throw std::invalid_argument("Dijkstra requires non-negative weights");
    }
    //vai al "cassetto" del nodo u e aggiungi in fondo della lista di adiacenza un nuovo arco verso v con peso w
    g[static_cast<size_t>(u)].push_back(Edge{v, w});
}

// Aggiunge un arco non orientato tra i nodi u e v con peso w
//per garantire che il grafo sia raggiungibile in entrambe le direzioni
inline void add_undirected_edge(Graph& g, int u, int v, double w) {
    add_directed_edge(g, u, v, w);
    add_directed_edge(g, v, u, w);
}