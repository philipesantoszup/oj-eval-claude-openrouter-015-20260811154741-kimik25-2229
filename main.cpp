#include <bits/stdc++.h>
using namespace std;

const int NUM_BUCKETS = 16;
const string IDX_FILES_PREFIX = "db_idx_";

inline size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_BUCKETS;
}

inline string getIndexFilename(size_t idx) {
    return IDX_FILES_PREFIX + to_string(idx) + ".dat";
}

// Use unordered_map with custom hash for better performance
struct Entry {
    vector<int> values;
};

// Key storage: use single string pool to reduce overhead
struct KeyPool {
    vector<char> data;  // Contiguous storage for all keys
    vector<pair<size_t, size_t>> offsets;  // (start, len) for each key

    size_t add(const string& k) {
        size_t start = data.size();
        for (char c : k) data.push_back(c);
        offsets.push_back({start, k.length()});
        return offsets.size() - 1;
    }

    string get(size_t idx) const {
        auto [start, len] = offsets[idx];
        return string(data.data() + start, len);
    }

    bool equal(size_t idx, const string& k) const {
        auto [start, len] = offsets[idx];
        if (len != k.length()) return false;
        return memcmp(data.data() + start, k.data(), len) == 0;
    }
};

struct Bucket {
    KeyPool keys;
    vector<Entry> entries;

    Entry* find(const string& k) {
        for (size_t i = 0; i < entries.size(); i++) {
            if (keys.equal(i, k)) return &entries[i];
        }
        return nullptr;
    }

    Entry& getOrCreate(const string& k) {
        for (size_t i = 0; i < entries.size(); i++) {
            if (keys.equal(i, k)) return entries[i];
        }
        keys.add(k);
        entries.emplace_back();
        return entries.back();
    }
};

Bucket buckets[NUM_BUCKETS];
bool modified[NUM_BUCKETS] = {false};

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

        for (int i = 0; i < numEntries; i++) {
            int keyLen;
            if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

            string key(keyLen, '\0');
            if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;

            int numVals;
            if (fread(&numVals, sizeof(int), 1, fp) != 1) break;

            Entry& entry = buckets[b].getOrCreate(key);
            entry.values.reserve(numVals);
            for (int j = 0; j < numVals; j++) {
                int val;
                if (fread(&val, sizeof(int), 1, fp) != 1) break;
                entry.values.push_back(val);
            }
        }
        fclose(fp);
    }
}

void saveData() {
    for (int b = 0; b < NUM_BUCKETS; b++) {
        if (!modified[b] && buckets[b].entries.empty()) continue;

        string idxFile = getIndexFilename(b);
        FILE* fp = fopen(idxFile.c_str(), "wb");
        if (!fp) continue;

        int numEntries = buckets[b].entries.size();
        fwrite(&numEntries, sizeof(int), 1, fp);

        for (size_t i = 0; i < buckets[b].entries.size(); i++) {
            string key = buckets[b].keys.get(i);
            const auto& values = buckets[b].entries[i].values;

            int keyLen = key.length();
            fwrite(&keyLen, sizeof(int), 1, fp);
            fwrite(key.c_str(), 1, keyLen, fp);

            int numVals = values.size();
            fwrite(&numVals, sizeof(int), 1, fp);

            for (int val : values) {
                fwrite(&val, sizeof(int), 1, fp);
            }
        }
        fclose(fp);
    }
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    Entry& entry = buckets[bucket].getOrCreate(key);

    auto it = lower_bound(entry.values.begin(), entry.values.end(), value);
    if (it == entry.values.end() || *it != value) {
        entry.values.insert(it, value);
        modified[bucket] = true;
    }
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    Entry* entry = buckets[bucket].find(key);
    if (!entry) return;

    auto it = lower_bound(entry->values.begin(), entry->values.end(), value);
    if (it != entry->values.end() && *it == value) {
        entry->values.erase(it);
        modified[bucket] = true;
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);
    Entry* entry = buckets[bucket].find(key);
    if (!entry || entry->values.empty()) {
        cout << "null\n";
        return;
    }

    for (size_t i = 0; i < entry->values.size(); i++) {
        if (i > 0) cout << ' ';
        cout << entry->values[i];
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

    saveData();

    return 0;
}
