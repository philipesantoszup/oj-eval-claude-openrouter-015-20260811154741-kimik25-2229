#include <bits/stdc++.h>
using namespace std;

const int NUM_BUCKETS = 16;
const string DATA_FILE = "db_data.dat";
const string IDX_FILES_PREFIX = "db_idx_";

inline size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_BUCKETS;
}

inline string getIndexFilename(size_t idx) {
    return IDX_FILES_PREFIX + to_string(idx) + ".dat";
}

// Index file format:
// [num_entries(4)] for each entry: [key_len(4)][key][num_values(4)][value(4)]*

// Data file format:
// [num_entries(4)] for each entry: [key_len(4)][key][value(4)]
// Only active (non-deleted) entries

struct Entry {
    string key;
    int value;
};

// In-memory storage: bucket -> key -> sorted values
unordered_map<string, set<int>> mem_data[NUM_BUCKETS];
bool modified[NUM_BUCKETS] = {false};

void loadData() {
    // Load index files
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

            set<int>& values = mem_data[b][key];
            for (int j = 0; j < numVals; j++) {
                int val;
                if (fread(&val, sizeof(int), 1, fp) != 1) break;
                values.insert(val);
            }
        }
        fclose(fp);
    }
}

void saveData() {
    // Save index files
    for (int b = 0; b < NUM_BUCKETS; b++) {
        if (!modified[b] && mem_data[b].empty()) continue;

        string idxFile = getIndexFilename(b);
        FILE* fp = fopen(idxFile.c_str(), "wb");
        if (!fp) continue;

        int numEntries = mem_data[b].size();
        fwrite(&numEntries, sizeof(int), 1, fp);

        for (const auto& [key, values] : mem_data[b]) {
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

    // Save data file with all entries
    FILE* fp = fopen(DATA_FILE.c_str(), "wb");
    if (fp) {
        int totalEntries = 0;
        for (int b = 0; b < NUM_BUCKETS; b++) {
            for (const auto& [key, values] : mem_data[b]) {
                totalEntries += values.size();
            }
        }
        fwrite(&totalEntries, sizeof(int), 1, fp);

        for (int b = 0; b < NUM_BUCKETS; b++) {
            for (const auto& [key, values] : mem_data[b]) {
                for (int val : values) {
                    int keyLen = key.length();
                    fwrite(&keyLen, sizeof(int), 1, fp);
                    fwrite(key.c_str(), 1, keyLen, fp);
                    fwrite(&val, sizeof(int), 1, fp);
                }
            }
        }
        fclose(fp);
    }
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    auto& values = mem_data[bucket][key];
    if (values.insert(value).second) {  // Only mark modified if actually inserted
        modified[bucket] = true;
    }
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    auto it = mem_data[bucket].find(key);
    if (it != mem_data[bucket].end()) {
        if (it->second.erase(value)) {
            modified[bucket] = true;
            if (it->second.empty()) {
                mem_data[bucket].erase(it);
            }
        }
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);
    auto it = mem_data[bucket].find(key);
    if (it == mem_data[bucket].end() || it->second.empty()) {
        cout << "null\n";
        return;
    }

    bool first = true;
    for (int val : it->second) {
        if (!first) cout << ' ';
        cout << val;
        first = false;
    }
    cout << '\n';
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // Create files if they don't exist
    {
        FILE* fp = fopen(DATA_FILE.c_str(), "rb");
        if (!fp) {
            fp = fopen(DATA_FILE.c_str(), "wb");
            if (fp) {
                int count = 0;
                fwrite(&count, sizeof(int), 1, fp);
                fclose(fp);
            }
        } else {
            fclose(fp);
        }
    }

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
