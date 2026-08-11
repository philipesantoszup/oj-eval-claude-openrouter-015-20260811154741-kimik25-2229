#include <bits/stdc++.h>
using namespace std;

const int NUM_BUCKETS = 16;
const string IDX_FILES_PREFIX = "db_idx_";
const int HASH_TABLE_SIZE = 8192; // Power of 2 for fast modulo

inline size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_BUCKETS;
}

inline string getIndexFilename(size_t idx) {
    return IDX_FILES_PREFIX + to_string(idx) + ".dat";
}

// Custom hash table with open addressing
// Each bucket has its own hash table stored in a flat vector
// Entry: key string -> sorted values vector

struct HashEntry {
    string key;
    vector<int> values;
    bool occupied = false;
};

// Using simple vector of entries for each bucket
// We use linear probing within the vector
vector<HashEntry> hash_tables[NUM_BUCKETS];
bool modified[NUM_BUCKETS] = {false};

// Simple hash function for cache indexing
size_t entryHash(const string& s) {
    size_t h = 0;
    for (char c : s) {
        h = h * 31 + c;
    }
    return h;
}

// Find entry in hash table
vector<int>* findEntry(int bucket, const string& key) {
    auto& table = hash_tables[bucket];
    if (table.empty()) return nullptr;

    size_t h = entryHash(key) % table.size();
    for (size_t i = 0; i < table.size(); i++) {
        size_t idx = (h + i) % table.size();
        if (!table[idx].occupied) return nullptr;
        if (table[idx].key == key) return &table[idx].values;
    }
    return nullptr;
}

// Insert or get entry
vector<int>* getOrCreateEntry(int bucket, const string& key) {
    auto& table = hash_tables[bucket];

    // Ensure table has space (load factor < 0.75)
    if (table.empty()) {
        table.resize(16);
    } else if (table.size() < 10000) { // Don't grow too large
        int occupied_count = 0;
        for (const auto& e : table) if (e.occupied) occupied_count++;
        if (occupied_count * 4 > table.size() * 3) { // Load factor > 0.75
            // Grow table
            vector<HashEntry> old_table = std::move(table);
            table.resize(old_table.size() * 2);
            for (auto& e : old_table) {
                if (e.occupied) {
                    size_t h = entryHash(e.key) % table.size();
                    for (size_t i = 0; i < table.size(); i++) {
                        size_t idx = (h + i) % table.size();
                        if (!table[idx].occupied) {
                            table[idx] = std::move(e);
                            break;
                        }
                    }
                }
            }
        }
    }

    size_t h = entryHash(key) % table.size();
    for (size_t i = 0; i < table.size(); i++) {
        size_t idx = (h + i) % table.size();
        if (!table[idx].occupied) {
            table[idx].key = key;
            table[idx].occupied = true;
            return &table[idx].values;
        }
        if (table[idx].key == key) {
            return &table[idx].values;
        }
    }

    // Table full - shouldn't happen with proper sizing
    return nullptr;
}

void loadData() {
    for (int b = 0; b < NUM_BUCKETS; b++) {
        string idxFile = getIndexFilename(b);
        FILE* fp = fopen(idxFile.c_str(), "rb");
        if (!fp) continue;

        int numEntries;
        if (fread(&numEntries, sizeof(int), 1, fp) != 1) {
            fclose(fp);
            continue;
        }

        // Pre-size the hash table
        int table_size = 16;
        while (table_size < numEntries * 4 / 3) table_size *= 2;
        hash_tables[b].resize(table_size);

        for (int i = 0; i < numEntries; i++) {
            int keyLen;
            if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

            string key(keyLen, '\0');
            if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;

            int numVals;
            if (fread(&numVals, sizeof(int), 1, fp) != 1) break;

            auto* values = getOrCreateEntry(b, key);
            if (values) {
                values->reserve(numVals);
                for (int j = 0; j < numVals; j++) {
                    int val;
                    if (fread(&val, sizeof(int), 1, fp) != 1) break;
                    values->push_back(val);
                }
            }
        }
        fclose(fp);
    }
}

void saveData() {
    for (int b = 0; b < NUM_BUCKETS; b++) {
        if (!modified[b] && hash_tables[b].empty()) continue;

        string idxFile = getIndexFilename(b);
        FILE* fp = fopen(idxFile.c_str(), "wb");
        if (!fp) continue;

        // Count occupied entries
        int numEntries = 0;
        for (const auto& e : hash_tables[b]) {
            if (e.occupied) numEntries++;
        }

        fwrite(&numEntries, sizeof(int), 1, fp);

        for (const auto& e : hash_tables[b]) {
            if (!e.occupied) continue;

            int keyLen = e.key.length();
            fwrite(&keyLen, sizeof(int), 1, fp);
            fwrite(e.key.c_str(), 1, keyLen, fp);

            int numVals = e.values.size();
            fwrite(&numVals, sizeof(int), 1, fp);

            for (int val : e.values) {
                fwrite(&val, sizeof(int), 1, fp);
            }
        }
        fclose(fp);
    }
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    auto* values = getOrCreateEntry(bucket, key);
    if (!values) return;

    // Binary search for insertion point
    auto it = lower_bound(values->begin(), values->end(), value);
    if (it == values->end() || *it != value) {
        values->insert(it, value);
        modified[bucket] = true;
    }
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    auto* values = findEntry(bucket, key);
    if (!values) return;

    auto it = lower_bound(values->begin(), values->end(), value);
    if (it != values->end() && *it == value) {
        values->erase(it);
        modified[bucket] = true;
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);
    auto* values = findEntry(bucket, key);
    if (!values || values->empty()) {
        cout << "null\n";
        return;
    }

    for (size_t i = 0; i < values->size(); i++) {
        if (i > 0) cout << ' ';
        cout << (*values)[i];
    }
    cout << '\n';
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // Create files if they don't exist
    for (int i = 0; i < NUM_BUCKETS; i++) {
        string idxFile = getIndexFilename(i);
        FILE* fp = fopen(idxFile.c_str(), "rb");
        if (!fp) {
            fp = fopen(idxFile.c_str(), "wb");
            if (fp) {
                int count = 0;
                fwrite(&count, sizeof(int), 1, fp);
                fclose(fp);
            }
        } else {
            fclose(fp);
        }
    }

    // Load existing data
    loadData();

    int n;
    cin >> n;

    string cmd, key;
    int value;

    for (int i = 0; i < n; i++) {
        cin >> cmd;

        if (cmd == "insert") {
            cin >> key >> value;
            insert(key, value);
        } else if (cmd == "delete") {
            cin >> key >> value;
            deleteEntry(key, value);
        } else if (cmd == "find") {
            cin >> key;
            find(key);
        }
    }

    // Save data
    saveData();

    return 0;
}
