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

// Memory-efficient storage using sorted vectors
// Key -> sorted values (no duplicates)
// Use map instead of unordered_map for memory efficiency

map<string, vector<int>> mem_data[NUM_BUCKETS];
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

            vector<int> values;
            values.reserve(numVals);
            for (int j = 0; j < numVals; j++) {
                int val;
                if (fread(&val, sizeof(int), 1, fp) != 1) break;
                values.push_back(val);
            }
            // Values are already sorted in file
            mem_data[b][key] = std::move(values);
        }
        fclose(fp);
    }
}

void saveData() {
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
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    auto& values = mem_data[bucket][key];

    // Binary search for insertion point
    auto it = lower_bound(values.begin(), values.end(), value);
    if (it == values.end() || *it != value) {
        values.insert(it, value);
        modified[bucket] = true;
    }
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    auto it = mem_data[bucket].find(key);
    if (it != mem_data[bucket].end()) {
        auto vit = lower_bound(it->second.begin(), it->second.end(), value);
        if (vit != it->second.end() && *vit == value) {
            it->second.erase(vit);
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

    const auto& values = it->second;
    for (size_t i = 0; i < values.size(); i++) {
        if (i > 0) cout << ' ';
        cout << values[i];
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
