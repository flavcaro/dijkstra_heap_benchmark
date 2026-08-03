#include "graph/graph.hpp"
#include "dijkstra/dijkstra_binary.hpp"
#include "dijkstra/dijkstra_dary.hpp"

#include <cmath>
#include <iostream>

//Test di correttezza minimale
//verifica che Dijkstra con binary e d-ary diano lo stesso risultato su un piccolo grafo fatto a mano
int main() {
    Graph g = make_graph(5);

    //arco 0->1 con peso 2.0
    add_directed_edge(g, 0, 1, 2.0);
    add_directed_edge(g, 0, 2, 5.0);
    add_directed_edge(g, 1, 2, 1.0);
    add_directed_edge(g, 1, 3, 2.0);
    add_directed_edge(g, 2, 3, 1.0);
    add_directed_edge(g, 3, 4, 3.0);

    int source = 0;

    //se il codice è corretto a e b devono contenere le stesse distanze
    //perchè Dijkstra è deterministico, cambia solo come trova il minimo non quale minimo trova
    DijkstraResult a = dijkstra_binary_heap_lazy(g, source);
    DijkstraResult b = dijkstra_dary_heap(g, source);

    bool ok = true;
    //Eps = epsilon
    const double EPS = 1e-9;

    for (int i = 0; i < static_cast<int>(g.size()); ++i) {
        std::cout << i << "  " << a.dist[i] << "  " << b.dist[i] << "\n";
        //calcola il valore assoluto della differenza tra le due distanze e lo confronta con un piccolo epsilon
        if (std::fabs(a.dist[i] - b.dist[i]) > EPS) {
            ok = false;
        }
    }

    if (ok) {
        std::cout << "[OK] Distances match.\n";
        return 0;
    }

    std::cout << "[ERROR] Distances do not match.\n";
    return 1;
}