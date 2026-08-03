#include "dijkstra/d_ary_heap.hpp"
#include "dijkstra/pairing_heap.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

//stress-test
//Si crea una quarta coda di riferimento (ReferenceQueue) che implementa le stesse operazioni in modo semplice e lineare
//Si eseguono le stesse operazioni sulle quattro code e si confrontano i risultati
//questo serve a capire se le implementazioni dell'heap sono corrette
namespace {

using Key = int;
using Value = int;
using Item = std::pair<Key, Value>;

//singolo passo del test: può essere inserimento, decrease-key o pop
struct Operation {
    //kind dice quale delle tre, id è l'identificativo dell'elemento, key è la chiave (distanza) associata all'elemento
    enum class Kind {
        Insert,
        DecreaseKey,
        Pop
    };

    Kind kind;
    Value id;
    Key key;
};

//Coda di riferimento, usata come verità di confronto
//vettore non ordinato di coppie (chiave, id) con ricerca lineare O(N) per decrease-key
class ReferenceQueue {
public:
    Value push(Key key) {
        const Value id = next_id_++;
        data_.push_back({key, id});
        return id;
    }

    void decrease_key(Value id, Key new_key) {
        auto it = std::find_if(data_.begin(), data_.end(), [id](const Item& item) {
            return item.second == id;
        });
        if (it == data_.end()) {
            throw std::runtime_error("ReferenceQueue decrease_key on missing id");
        }
        it->first = new_key;
    }

    Item top() const {
        if (data_.empty()) {
            throw std::runtime_error("ReferenceQueue is empty");
        }
        //per trovare il minimo scorre tutto il vettore e confronta le chiavi, O(N)
        return *std::min_element(data_.begin(), data_.end(), [](const Item& a, const Item& b) {
            if (a.first != b.first) {
                return a.first < b.first;
            }
            return a.second < b.second;
        });
    }

    Item pop() {
        Item best = top();
        auto it = std::find_if(data_.begin(), data_.end(), [best](const Item& item) {
            return item == best;
        });
        data_.erase(it);
        return best;
    }

    bool empty() const {
        return data_.empty();
    }

    std::size_t size() const {
        return data_.size();
    }

private:
    Value next_id_ = 0;
    std::vector<Item> data_;
};

//Wrapper per Binary heap "lazy" (priority_queue con lazy deletion)
class BinaryLazyQueue {
public:
    Value push(Key key) {
        const Value id = next_id_++;
        ensure_capacity(id);
        alive_[id] = true;
        current_key_[id] = key;
        pq_.push({key, id});
        ++size_;
        return id;
    }

    void decrease_key(Value id, Key new_key) {
        ensure_capacity(id);
        if (!alive_[id]) {
            throw std::runtime_error("BinaryLazyQueue decrease_key on inactive id");
        }
        current_key_[id] = new_key;
        pq_.push({new_key, id});
    }

    Item top() {
        //prune scarta i duplicati pbsoleti prima di leggere il top
        prune();
        if (pq_.empty()) {
            throw std::runtime_error("BinaryLazyQueue is empty");
        }
        return pq_.top();
    }

    Item pop() {
        prune();
        if (pq_.empty()) {
            throw std::runtime_error("BinaryLazyQueue is empty");
        }

        Item best = pq_.top();
        pq_.pop();
        alive_[best.second] = false;
        --size_;
        return best;
    }

    bool empty() {
        prune();
        return size_ == 0;
    }

    std::size_t size() const {
        return size_;
    }

private:
    void ensure_capacity(Value id) {
        if (id >= static_cast<Value>(alive_.size())) {
            alive_.resize(static_cast<std::size_t>(id) + 1, false);
            current_key_.resize(static_cast<std::size_t>(id) + 1, 0);
        }
    }

    void prune() {
        while (!pq_.empty()) {
            const Item& best = pq_.top();
            const Value id = best.second;
            if (id < 0 || id >= static_cast<Value>(alive_.size())) {
                pq_.pop();
                continue;
            }
            if (!alive_[id] || current_key_[id] != best.first) {
                pq_.pop();
                continue;
            }
            break;
        }
    }

    Value next_id_ = 0;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq_;
    std::vector<bool> alive_;
    std::vector<Key> current_key_;
    std::size_t size_ = 0;
};

//Wrapper generico per d-ary heap e pairing heap, con gestione degli handle per decrease-key
//il Wrapper tiene un vettore di handles per ricordare dove si trova ogni id nell'heap
template <typename Heap>
class HeapQueue {
public:
    Value push(Key key) {
        const Value id = next_id_++;
        ensure_capacity(id);
        handles_[id] = heap_.push(key, id);
        return id;
    }

    void decrease_key(Value id, Key new_key) {
        if (id < 0 || id >= static_cast<Value>(handles_.size()) || handles_[id] == nullptr) {
            throw std::runtime_error("HeapQueue decrease_key on missing handle");
        }
        heap_.decrease_key(handles_[id], new_key);
    }

    Item top() {
        return heap_.top();
    }

    Item pop() {
        Item best = heap_.top();
        heap_.pop();
        handles_[best.second] = nullptr;
        return best;
    }

    bool empty() const {
        return heap_.empty();
    }

    std::size_t size() const {
        return heap_.size();
    }

private:
    void ensure_capacity(Value id) {
        if (id >= static_cast<Value>(handles_.size())) {
            handles_.resize(static_cast<std::size_t>(id) + 1, nullptr);
        }
    }

    Heap heap_;
    Value next_id_ = 0;
    std::vector<typename Heap::Handle> handles_;
};

// Configurazione del test: numero totale di operazioni, numero di inserimenti, decrease-key e pop, seme per la generazione casuale
struct Config {
    int total_ops = 100;
    int insert_ops = 30;
    int decrease_ops = 40;
    int pop_ops = 30;
    unsigned seed = 42;
    bool verbose = false;
    std::string csv_path;
    std::string md_path;
};

Config parse_config(int argc, char** argv) {
    Config cfg;
    if (argc > 1) cfg.total_ops = std::stoi(argv[1]);
    if (argc > 2) cfg.insert_ops = std::stoi(argv[2]);
    if (argc > 3) cfg.decrease_ops = std::stoi(argv[3]);
    if (argc > 4) cfg.pop_ops = std::stoi(argv[4]);
    if (argc > 5) cfg.seed = static_cast<unsigned>(std::stoul(argv[5]));

    for (int i = 6; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "1" || arg == "true" || arg == "--verbose") {
            cfg.verbose = true;
        } else if (arg.rfind("--csv=", 0) == 0) {
            cfg.csv_path = arg.substr(6);
        } else if (arg == "--csv" && i + 1 < argc) {
            cfg.csv_path = argv[++i];
        } else if (arg.rfind("--md=", 0) == 0) {
            cfg.md_path = arg.substr(5);
        } else if (arg == "--md" && i + 1 < argc) {
            cfg.md_path = argv[++i];
        }
    }

    if (cfg.total_ops <= 0) throw std::invalid_argument("total_ops must be positive");
    if (cfg.insert_ops < 0 || cfg.decrease_ops < 0 || cfg.pop_ops < 0) 
        throw std::invalid_argument("operation counts must be non-negative");
    if (cfg.insert_ops + cfg.decrease_ops + cfg.pop_ops != cfg.total_ops) 
        throw std::invalid_argument("operation counts must sum to total_ops");
    if (cfg.insert_ops < cfg.pop_ops) 
        throw std::invalid_argument("insert_ops must be at least pop_ops to avoid empty pops");

    return cfg;
}

//costruisco una sequenza pseuso-casuale di operazioni: inserimenti, decrease-key e pop
// garantendo che la coda non diventi mai vuota quando si esegue un pop
std::vector<Operation> build_plan(const Config& cfg) {
    // Inizializza il generatore di numeri casuali
    std::mt19937 rng(cfg.seed);
    // Vettore di operazioni da restituire
    std::vector<Operation> plan;
    // Prealloca lo spazio per le operazioni
    plan.reserve(static_cast<std::size_t>(cfg.total_ops));

    // Contatori per tenere traccia di quante operazioni rimangono da eseguire
    int rem_inserts = cfg.insert_ops;
    int rem_decreases = cfg.decrease_ops;
    int rem_pops = cfg.pop_ops;

    std::vector<Value> active_ids;
    std::vector<Key> current_keys;
    Value next_id = 0;

    // Distribuzioni per generare chiavi casuali e decrementi per decrease-key
    std::uniform_int_distribution<Key> insert_key_dist(10000, 1'000'000);
    std::uniform_int_distribution<int> decrease_delta_dist(1, 100);

    // Costruisce la sequenza di operazioni
    for (int i = 0; i < cfg.total_ops; ++i) {
        std::vector<int> available_choices;
        
        // Determina quali operazioni sono disponibili in base a quante ne rimangono e allo stato della coda
        if (rem_inserts > 0) available_choices.push_back(0);
        if (rem_decreases > 0 && !active_ids.empty()) available_choices.push_back(1);
        if (rem_pops > 0 && !active_ids.empty()) {
            const bool must_keep_one_item = (rem_inserts == 0 && rem_decreases > 0 && active_ids.size() == 1);
            if (!must_keep_one_item) available_choices.push_back(2);
        }

        if (available_choices.empty()) {
            if (rem_inserts > 0) available_choices.push_back(0);
            else throw std::runtime_error("Impossibile completare il piano senza violare la coerenza della coda.");
        }

        // Sceglie casualmente un'operazione tra quelle disponibili
        std::uniform_int_distribution<std::size_t> pick_choice(0, available_choices.size() - 1);
        int choice = available_choices[pick_choice(rng)];

        Operation op{};
        if (choice == 0) { 
            // Inserimento di un nuovo elemento
            op.kind = Operation::Kind::Insert;
            // Genera una chiave casuale per l'inserimento
            op.id = next_id++;
            op.key = insert_key_dist(rng);
            active_ids.push_back(op.id);
            current_keys.push_back(op.key);
            // Aggiorna il contatore delle operazioni rimanenti
            rem_inserts--;
        } 
        else if (choice == 1) { 
            // Decrease-key su un elemento esistente
            std::uniform_int_distribution<std::size_t> pick_idx(0, active_ids.size() - 1);
            // Sceglie un elemento casuale tra quelli attivi per il decrease-key
            size_t pos = pick_idx(rng);
            
            op.kind = Operation::Kind::DecreaseKey;
            op.id = active_ids[pos];
            // Genera un decremento casuale per la chiave
            Key delta = decrease_delta_dist(rng);
            // Assicura che la nuova chiave non diventi negativa
            op.key = std::max<Key>(0, current_keys[pos] - delta); 
            
            current_keys[pos] = op.key;
            rem_decreases--;
        } 
        else {
            // Pop dell'elemento con chiave minima 
            auto min_it = std::min_element(current_keys.begin(), current_keys.end());
            // Trova la posizione dell'elemento con chiave minima
            size_t pos = std::distance(current_keys.begin(), min_it);

            op.kind = Operation::Kind::Pop;
            op.id = active_ids[pos];
            op.key = current_keys[pos];

            // Rimuove l'elemento estratto dalle liste di tracking
            active_ids.erase(active_ids.begin() + pos);
            current_keys.erase(current_keys.begin() + pos);
            rem_pops--;
        }
        plan.push_back(op);
    }

    return plan;
}

template <typename Q1, typename Q2, typename Q3>
// check_all_equal: Verifica che le tre code abbiano la stessa size
//che la top() e la pop() restituiscano la stessa chiave (key) della coda di riferimento
bool check_all_equal(const std::string& phase, Q1& q1, Q2& q2, Q3& q3, const ReferenceQueue& ref, bool verbose = false) {
    if (q1.size() != ref.size() || q2.size() != ref.size() || q3.size() != ref.size()) {
        std::cerr << "[ERROR] size mismatch after " << phase << "\n";
        std::cerr << " Sizes -> Ref: " << ref.size() << " | Bin: " << q1.size() 
                  << " | DAry: " << q2.size() << " | Pair: " << q3.size() << "\n";
        return false;
    }

    if (!ref.empty()) {
        const Item expected = ref.top();
        const Item a = q1.top();
        const Item b = q2.top();
        const Item c = q3.top();

        if (verbose) {
            std::cout << "[VERBOSE] " << phase << "\n"
                      << "  Ref   -> key=" << expected.first << " id=" << expected.second << "\n"
                      << "  Binary-> key=" << a.first << " id=" << a.second << "\n"
                      << "  DAry  -> key=" << b.first << " id=" << b.second << "\n"
                      << "  Pair  -> key=" << c.first << " id=" << c.second << "\n";
        }

        // Tolleriamo ID diversi SE E SOLO SE le chiavi di priorità sono identiche
        if (expected.first != a.first || expected.first != b.first || expected.first != c.first) {
            std::cerr << "[ERROR] top key mismatch after " << phase << "\n";
            std::cerr << "  reference key=" << expected.first << "\n";
            std::cerr << "  binary key=" << a.first << "\n";
            std::cerr << "  dary key=" << b.first << "\n";
            std::cerr << "  pairing key=" << c.first << "\n";
            return false;
        }
    }
    return true;
}


void write_csv_header(std::ofstream& out) {
    out << "step,phase,event_key,event_id,ref_key,ref_id,binary_key,binary_id,dary_key,dary_id,pair_key,pair_id\n";
}

void write_csv_row(std::ofstream& out,
                   int step,
                   const std::string& phase,
                   const Item& event_item,
                   const Item& ref_item,
                   const Item& binary_item,
                   const Item& dary_item,
                   const Item& pairing_item) {
    out << step << ','
        << phase << ','
        << event_item.first << ',' << event_item.second << ','
        << ref_item.first << ',' << ref_item.second << ','
        << binary_item.first << ',' << binary_item.second << ','
        << dary_item.first << ',' << dary_item.second << ','
        << pairing_item.first << ',' << pairing_item.second << '\n';
}

void write_md_header(std::ofstream& out) {
    out << "| step | phase | event_key | event_id | ref_key | ref_id | binary_key | binary_id | dary_key | dary_id | pair_key | pair_id |\n";
    out << "|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n";
}

void write_md_row(std::ofstream& out,
                  int step,
                  const std::string& phase,
                  const Item& event_item,
                  const Item& ref_item,
                  const Item& binary_item,
                  const Item& dary_item,
                  const Item& pairing_item) {
    out << "| " << step << " | " << phase << " | "
        << event_item.first << " | " << event_item.second << " | "
        << ref_item.first << " | " << ref_item.second << " | "
        << binary_item.first << " | " << binary_item.second << " | "
        << dary_item.first << " | " << dary_item.second << " | "
        << pairing_item.first << " | " << pairing_item.second << " |\n";
}
}

int main(int argc, char** argv) {
    try {
        // Analizza la configurazione e costruisce il piano di operazioni
        const Config cfg = parse_config(argc, argv);
        const std::vector<Operation> plan = build_plan(cfg);

        if (cfg.verbose) {
            std::cout << "[INFO] Verbose mode enabled\n"
                      << "       total_ops=" << cfg.total_ops << " inserts=" << cfg.insert_ops
                      << " decrease_keys=" << cfg.decrease_ops << " pops=" << cfg.pop_ops
                      << " seed=" << cfg.seed << "\n";
        }

        std::ofstream csv;
        std::ofstream md;
        if (!cfg.csv_path.empty()) {
            csv.open(cfg.csv_path);
            if (!csv) {
                std::cerr << "[ERROR] Cannot open CSV output file: " << cfg.csv_path << "\n";
                return 1;
            }
            write_csv_header(csv);
            if (cfg.verbose) {
                std::cout << "[INFO] CSV table will be written to: " << cfg.csv_path << "\n";
            }
        }

        if (!cfg.md_path.empty()) {
            md.open(cfg.md_path);
            if (!md) {
                std::cerr << "[ERROR] Cannot open Markdown output file: " << cfg.md_path << "\n";
                return 1;
            }
            write_md_header(md);
            if (cfg.verbose) {
                std::cout << "[INFO] Markdown table will be written to: " << cfg.md_path << "\n";
            }
        }

        //crea le quattro code
        ReferenceQueue reference;
        BinaryLazyQueue binary;
        HeapQueue<DAryHeap<Key, Value, 4>> dary;
        HeapQueue<PairingHeap<Key, Value>> pairing;

        int op_count = 0;
        //per ogni operazione del piano, la esegue in parallelo sulle 4 code
        //e verifica che diano sempre lo stesso risultato
        for (const Operation& op : plan) {
            op_count++;
            if (op.kind == Operation::Kind::Insert) {
                reference.push(op.key);
                binary.push(op.key);
                dary.push(op.key);
                pairing.push(op.key);

                if (csv) {
                    const Item event_item{op.key, static_cast<int>(op.id)};
                    const Item ref_item = reference.top();
                    const Item binary_item = binary.top();
                    const Item dary_item = dary.top();
                    const Item pairing_item = pairing.top();
                    write_csv_row(csv, op_count, "insert", event_item, ref_item, binary_item, dary_item, pairing_item);
                }

                if (md) {
                    const Item event_item{op.key, static_cast<int>(op.id)};
                    const Item ref_item = reference.top();
                    const Item binary_item = binary.top();
                    const Item dary_item = dary.top();
                    const Item pairing_item = pairing.top();
                    write_md_row(md, op_count, "insert", event_item, ref_item, binary_item, dary_item, pairing_item);
                }

                if (!check_all_equal("insert (Op " + std::to_string(op_count) + ")", binary, dary, pairing, reference, cfg.verbose)) {
                    return 1;
                }
            }
            else if (op.kind == Operation::Kind::DecreaseKey) {
                reference.decrease_key(op.id, op.key);
                binary.decrease_key(op.id, op.key);
                dary.decrease_key(op.id, op.key);
                pairing.decrease_key(op.id, op.key);

                if (csv) {
                    const Item event_item{op.key, static_cast<int>(op.id)};
                    const Item ref_item = reference.top();
                    const Item binary_item = binary.top();
                    const Item dary_item = dary.top();
                    const Item pairing_item = pairing.top();
                    write_csv_row(csv, op_count, "decrease-key", event_item, ref_item, binary_item, dary_item, pairing_item);
                }

                if (md) {
                    const Item event_item{op.key, static_cast<int>(op.id)};
                    const Item ref_item = reference.top();
                    const Item binary_item = binary.top();
                    const Item dary_item = dary.top();
                    const Item pairing_item = pairing.top();
                    write_md_row(md, op_count, "decrease-key", event_item, ref_item, binary_item, dary_item, pairing_item);
                }

                if (!check_all_equal("decrease-key (Op " + std::to_string(op_count) + ")", binary, dary, pairing, reference, cfg.verbose)) {
                    return 1;
                }
            }
            else if (op.kind == Operation::Kind::Pop) {
                const Item expected = reference.pop();
                const Item got_binary = binary.pop();
                const Item got_dary = dary.pop();
                const Item got_pairing = pairing.pop();

                if (csv) {
                    write_csv_row(csv, op_count, "pop", expected, expected, got_binary, got_dary, got_pairing);
                }

                if (md) {
                    write_md_row(md, op_count, "pop", expected, expected, got_binary, got_dary, got_pairing);
                }

                if (cfg.verbose) {
                    std::cout << "[VERBOSE] pop (Op " << op_count << ")\n"
                              << "  Ref   -> key=" << expected.first << " id=" << expected.second << "\n"
                              << "  Binary-> key=" << got_binary.first << " id=" << got_binary.second << "\n"
                              << "  DAry  -> key=" << got_dary.first << " id=" << got_dary.second << "\n"
                              << "  Pair  -> key=" << got_pairing.first << " id=" << got_pairing.second << "\n";
                }

                // Tolleriamo la divergenza dell'ID estratto solo se l'elemento ha lo stesso identico costo (chiave)
                if (expected.first != got_binary.first || expected.first != got_dary.first || expected.first != got_pairing.first) {
                    std::cerr << "[ERROR] pop key mismatch at Op " << op_count << "\n";
                    std::cerr << "  reference key=" << expected.first << "\n";
                    std::cerr << "  binary key=" << got_binary.first << "\n";
                    std::cerr << "  dary key=" << got_dary.first << "\n";
                    std::cerr << "  pairing key=" << got_pairing.first << "\n";
                    return 1;
                }

                if (!check_all_equal("pop (Op " + std::to_string(op_count) + ")", binary, dary, pairing, reference, cfg.verbose)) {
                    return 1;
                }
            }
        }


        // DRAINING FINALE TOLLERANTE AI DUPLICATI
        std::cout << "Draining and verifying final heap contents...\n";
        int drain_step = 0;
        
        // Drenaggio finale delle code
        //il test svuota le code rimaste e confronta ogni estrazione con la coda di riferimento 
        //serve per verificare che non ci siano duplicati o elementi residui
        //e verifica che le chiavi estratte siano coerenti tra tutte le implementazioni
        while (!reference.empty()) {
            drain_step++;
            Item ref_top = reference.pop();
            Item bin_top{ -1, -1 };
            Item dary_top{ -1, -1 };
            Item pair_top{ -1, -1 };

            if (cfg.verbose) {
                std::cout << "[VERBOSE] draining step " << drain_step << "\n"
                          << "  Ref top -> key=" << ref_top.first << " id=" << ref_top.second << "\n";
            }

            // 1. Verifica Binary Heap
            if (!binary.empty()) {
                bin_top = binary.pop();
                if (cfg.verbose) {
                    std::cout << "  Binary  -> key=" << bin_top.first << " id=" << bin_top.second << "\n";
                }
                if (bin_top.first != ref_top.first) {
                    std::cerr << "[CRITICAL ERROR] Binary Heap fallito al passo di drenaggio " << drain_step << "\n"
                              << "  Chiave Attesa (Ref): " << ref_top.first << "\n"
                              << "  Chiave Trovata (Bin): " << bin_top.first << "\n";
                    return 1;
                }
            } else {
                std::cerr << "[CRITICAL ERROR] Binary Heap vuoto in anticipo al passo " << drain_step << "\n";
                return 1;
            }

            // 2. Verifica D-Ary Heap
            if (!dary.empty()) {
                dary_top = dary.pop();
                if (cfg.verbose) {
                    std::cout << "  DAry    -> key=" << dary_top.first << " id=" << dary_top.second << "\n";
                }
                if (dary_top.first != ref_top.first) {
                    std::cerr << "[CRITICAL ERROR] D-Ary Heap fallito al passo di drenaggio " << drain_step << "\n"
                              << "  Chiave Attesa (Ref):  " << ref_top.first << "\n"
                              << "  Chiave Trovata (DAry): " << dary_top.first << "\n";
                    return 1;
                }
            } else {
                std::cerr << "[CRITICAL ERROR] D-Ary Heap vuoto in anticipo al passo " << drain_step << "\n";
                return 1;
            }

            // 3. Verifica Pairing Heap
            if (!pairing.empty()) {
                pair_top = pairing.pop();
                if (cfg.verbose) {
                    std::cout << "  Pair    -> key=" << pair_top.first << " id=" << pair_top.second << "\n";
                }
                if (pair_top.first != ref_top.first) {
                    std::cerr << "[CRITICAL ERROR] Pairing Heap fallito al passo di drenaggio " << drain_step << "\n"
                              << "  Chiave Attesa (Ref):   " << ref_top.first << "\n"
                              << "  Chiave Trovata (Pair):  " << pair_top.first << "\n";
                    return 1;
                }
            } else {
                std::cerr << "[CRITICAL ERROR] Pairing Heap vuoto in anticipo al passo " << drain_step << "\n";
                return 1;
            }

            if (csv) {
                write_csv_row(csv, op_count + drain_step, "drain", ref_top, ref_top, bin_top, dary_top, pair_top);
            }

            if (md) {
                write_md_row(md, op_count + drain_step, "drain", ref_top, ref_top, bin_top, dary_top, pair_top);
            }
        }

        // Controllo elementi residui orfani
        if (!binary.empty() || !dary.empty() || !pairing.empty()) {
            std::cerr << "[CRITICAL ERROR] Elementi rimasti negli heap abusivamente dopo il drenaggio completo.\n";
            return 1;
        }

        std::cout << "[OK] Heap pilot passed successfully!\n"
                  << "Executed " << cfg.total_ops << " operations:\n"
                  << " -> " << cfg.insert_ops << " inserts\n"
                  << " -> " << cfg.decrease_ops << " decrease-keys\n"
                  << " -> " << cfg.pop_ops << " pops\n";
        return 0;

    } catch (const std::exception& ex) {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
}