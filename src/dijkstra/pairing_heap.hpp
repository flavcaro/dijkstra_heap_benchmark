#pragma once

#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

// Implementazione di un Pairing Heap minimo.
template <typename Key, typename Value, typename Compare = std::less<Key>>

class PairingHeap {
public:
    //Nodo del pairing heap
    //ogni nodo contiene:
    // - una chiave
    // - un valore
    // - un puntatore al figlio più a sinistra
    // - un puntatore al fratello destro
    // - un puntatore al genitore
    struct Node {
        Key key;
        Value value;
        Node* child;
        Node* sibling;
        Node* parent;

        //costruttore del nodo, inizializza i puntatori a nullptr
        Node(const Key& k, const Value& v)
            : key(k), value(v), child(nullptr), sibling(nullptr), parent(nullptr) {}
    };

    // Handle per decrease-key, rappresentato come puntatore al nodo
    using Handle = Node*;

    PairingHeap() : root_(nullptr), size_(0), comp_(Compare()) {}

    //distruttore
    ~PairingHeap() {
        destroy(root_);
    }

    // Controlla se il pairing heap è vuoto -> true
    bool empty() const {
        return root_ == nullptr;
    }

    // Restituisce il numero di elementi nel pairing heap
    std::size_t size() const {
        return size_;
    }

    // Restituisce la coppia (chiave, valore) del nodo con chiave minima
    std::pair<Key, Value> top() const {
        if (!root_) {
            throw std::runtime_error("PairingHeap is empty");
        }
        return {root_->key, root_->value};
    }

    // Inserisce un nuovo elemento con chiave e valore specificati
    // restituendo un handle al nodo creato
    Handle push(const Key& key, const Value& value) {
        //allocazione del nodo in RAM
        Node* node = new Node(key, value);
        //si fonde il nodo con l'heap esistente
        root_ = meld(root_, node);
        ++size_;
        return node;
    }

    //Estrae il nodo con chiave minima, O(logn) ammortizzato
    //Dopo la rimozione, i figli del nodo rimosso vengono uniti in un nuovo pairing heap
    void pop() {
        if (!root_) {
            throw std::runtime_error("PairingHeap is empty");
        }

        Node* old_root = root_;

        if (!root_->child) {
            // Se non ci sono figli, l'heap diventa vuoto
            root_ = nullptr;
        } else {
            root_ = two_pass_meld(root_->child);
            if (root_) {
                root_->parent = nullptr;
            }
        }

        delete old_root;
        --size_;
    }

    // Decrease-key: dato un handle al nodo e una nuova chiave, aggiorna la chiave del nodo O(1)
    // Se la nuova chiave è minore di quella attuale, il nodo viene spostato nella posizione corretta nel pairing heap
    void decrease_key(Handle node, const Key& new_key) {
        if (!node) {
            throw std::runtime_error("Invalid handle in decrease_key");
        }

        // Verifica che la nuova chiave sia effettivamente minore di quella attuale
        if (!comp_(new_key, node->key) && !equal_keys(new_key, node->key)) {
            throw std::runtime_error("New key is not smaller than current key");
        }

        node->key = new_key;

        // Se il nodo è già la radice, non è necessario fare nulla
        if (node == root_) {
            return;
        }

        // Se la nuova chiave è minore di quella del genitore, taglia il nodo e uniscilo alla radice
        //cut + meld = O(1)
        if (node->parent && comp_(node->key, node->parent->key)) {
            cut(node);
            root_ = meld(root_, node);
        }
    }

private:
    Node* root_;
    std::size_t size_;
    Compare comp_;

    //Verifica se due chiavi sono considerate uguali secondo il comparatore
    bool equal_keys(const Key& a, const Key& b) const {
        return !comp_(a, b) && !comp_(b, a);
    }

    //libera ricorsivamente la memoria occupata dai nodi del pairing heap
    void destroy(Node* node) {
        if (!node) {
            return;
        }

        Node* child = node->child;
        while (child) {
            Node* next = child->sibling;
            //elimina ricorsivamente ogni figlio
            destroy(child);
            child = next;
        }

        delete node;
    }

    // Unisce due alberi di pairing heap O(1)
    //restituisce la radice del nuovo albero risultante
    Node* meld(Node* a, Node* b) {
        if (!a) return b;
        if (!b) return a;

        //a quello con chiave minore diventa il genitore
        if (comp_(b->key, a->key)) {
            std::swap(a, b);
        }

        b->parent = a;
        //b si mette in testa alla lista figli di a
        b->sibling = a->child;
        a->child = b;

        return a;
    }

    // Taglia un nodo e tutto il sottoalbero modificando i puntatori del genitore e dei fratelli
    // Dopo il taglio, il nodo viene fuso con la radice dell'heap tramite meld
    void cut(Node* node) {
        Node* parent = node->parent;
        if (!parent) {
            return;
        }

        if (parent->child == node) {
            parent->child = node->sibling;
        } else {
            Node* prev = parent->child;
            while (prev && prev->sibling != node) {
                prev = prev->sibling;
            }
            if (prev) {
                prev->sibling = node->sibling;
            }
        }

        node->parent = nullptr;
        node->sibling = nullptr;
    }

    // Esegue la procedura di "two-pass melding" sui figli di un nodo rimosso
    // Questa procedura unisce i figli in coppie e poi unisce i risultati in un unico albero
    Node* two_pass_meld(Node* first_sibling) {
        if (!first_sibling) {
            return nullptr;
        }

        std::vector<Node*> trees;
        Node* curr = first_sibling;

        // Prima fase: unisci i figli in coppie
        while (curr) {
            Node* a = curr;
            Node* b = curr->sibling;

            // Avanza il puntatore curr di due nodi per preparare il ciclo successivo
            curr = nullptr;
            if (b) {
                curr = b->sibling;
            }

            a->parent = nullptr;
            a->sibling = nullptr;

            if (b) {
                //isola i due nodi, se trova una coppia valida (a,b) li fonde in un unico albero e lo aggiunge al vettore trees
                b->parent = nullptr;
                b->sibling = nullptr;
                trees.push_back(meld(a, b)); //fonde la coppia
            } else {
                trees.push_back(a); //se c'è un nodo dispari, lo aggiunge direttamente
            }
            //Risultato del Passaggio 1: 
        // Se avevi 6 figli orfani (1 -> 2 -> 3 -> 4 -> 5 -> 6), ora nel vettore trees avrai 3 sottoalberi combinati: [meld(1,2), meld(3,4), meld(5,6)].
        }
        
        // Seconda fase: scansione da destra a sinistra
        //unisci tutti gli alberi risultanti in un unico albero
        //si imposta results come l'ultimo albero del vettore trees e si fonde con gli altri alberi in ordine inverso
        Node* result = trees.back();
        for (int i = static_cast<int>(trees.size()) - 2; i >= 0; --i) {
            result = meld(trees[i], result);
        }

        return result;
    }
};