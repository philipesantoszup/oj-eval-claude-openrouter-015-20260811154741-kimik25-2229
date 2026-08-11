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

// Data file format: [key_len(4)][key][value(4)]
// Index entry: [key_len(4)][key][num_values(4)][value1(4)][pos1(8)][value2(4)][pos2(8)]...
// Position is byte offset in data file

struct IndexValue {
    int value;
    long long pos;
};

// In-memory representation of index for a bucket
unordered_map<string, vector<IndexValue>> mem_indices[NUM_BUCKETS];
bool indices_loaded[NUM_BUCKETS] = {false};

FILE* data_fp = nullptr;

void loadBucketIndex(int bucket) {
    if (indices_loaded[bucket]) return;

    string idxFile = getIndexFilename(bucket);
    FILE* fp = fopen(idxFile.c_str(), "rb");
    if (!fp) {
        indices_loaded[bucket] = true;
        return;
    }

    int num_keys;
    if (fread(&num_keys, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        indices_loaded[bucket] = true;
        return;
    }

    for (int i = 0; i < num_keys; i++) {
        int keyLen;
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        string key(keyLen, '\0');
        if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;

        int num_values;
        if (fread(&num_values, sizeof(int), 1, fp) != 1) break;

        vector<IndexValue> values;
        values.reserve(num_values);

        for (int j = 0; j < num_values; j++) {
            IndexValue iv;
            if (fread(&iv.value, sizeof(int), 1, fp) != 1) break;
            if (fread(&iv.pos, sizeof(long long), 1, fp) != 1) break;
            values.push_back(iv);
        }

        mem_indices[bucket][key] = std::move(values);
    }

    fclose(fp);
    indices_loaded[bucket] = true;
}

void saveBucketIndex(int bucket) {
    string idxFile = getIndexFilename(bucket);
    FILE* fp = fopen(idxFile.c_str(), "wb");
    if (!fp) return;

    int num_keys = mem_indices[bucket].size();
    fwrite(&num_keys, sizeof(int), 1, fp);

    for (const auto& [key, values] : mem_indices[bucket]) {
        int keyLen = key.length();
        fwrite(&keyLen, sizeof(int), 1, fp);
        fwrite(key.c_str(), 1, keyLen, fp);

        int num_values = values.size();
        fwrite(&num_values, sizeof(int), 1, fp);

        for (const auto& iv : values) {
            fwrite(&iv.value, sizeof(int), 1, fp);
            fwrite(&iv.pos, sizeof(long long), 1, fp);
        }
    }

    fclose(fp);
}

void initDataFile() {
    data_fp = fopen(DATA_FILE.c_str(), "a+b");
    if (!data_fp) {
        data_fp = fopen(DATA_FILE.c_str(), "w+b");
    }
}

void closeDataFile() {
    if (data_fp) {
        fclose(data_fp);
        data_fp = nullptr;
    }
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    loadBucketIndex(bucket);

    auto& entries = mem_indices[bucket][key];

    // Check if value already exists
    for (const auto& e : entries) {
        if (e.value == value) return;
    }

    // Append to data file
    if (!data_fp) initDataFile();
    fseek(data_fp, 0, SEEK_END);
    long long pos = ftell(data_fp);

    int keyLen = key.length();
    fwrite(&keyLen, sizeof(int), 1, data_fp);
    fwrite(key.c_str(), 1, keyLen, data_fp);
    fwrite(&value, sizeof(int), 1, data_fp);
    fflush(data_fp);

    entries.push_back({value, pos});

    // Keep entries sorted by value for faster output
    // Using insertion sort since we usually append
    for (int i = (int)entries.size() - 2; i >= 0; i--) {
        if (entries[i].value > entries[i+1].value) {
            swap(entries[i], entries[i+1]);
        } else {
            break;
        }
    }
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    loadBucketIndex(bucket);

    auto it = mem_indices[bucket].find(key);
    if (it == mem_indices[bucket].end()) return;

    auto& entries = it->second;
    for (auto vit = entries.begin(); vit != entries.end(); ++vit) {
        if (vit->value == value) {
            // Mark as deleted in data file by setting keyLen to -1
            if (!data_fp) initDataFile();
            fseek(data_fp, vit->pos, SEEK_SET);
            int keyLen = -1;
            fwrite(&keyLen, sizeof(int), 1, data_fp);
            fflush(data_fp);

            entries.erase(vit);
            if (entries.empty()) {
                mem_indices[bucket].erase(it);
            }
            return;
        }
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);
    loadBucketIndex(bucket);

    auto it = mem_indices[bucket].find(key);
    if (it == mem_indices[bucket].end() || it->second.empty()) {
        cout << "null\n";
        return;
    }

    const auto& entries = it->second;

    // Verify entries are not deleted
    vector<int> values;
    values.reserve(entries.size());

    if (!data_fp) initDataFile();

    for (const auto& e : entries) {
        fseek(data_fp, e.pos, SEEK_SET);
        int keyLen;
        if (fread(&keyLen, sizeof(int), 1, data_fp) == 1 && keyLen > 0) {
            values.push_back(e.value);
        }
    }

    if (values.empty()) {
        cout << "null\n";
    } else {
        // Already sorted from insert
        for (size_t i = 0; i < values.size(); i++) {
            if (i > 0) cout << ' ';
            cout << values[i];
        }
        cout << '\n';
    }
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // Create files if they don't exist
    {
        FILE* fp = fopen(DATA_FILE.c_str(), "rb");
        if (!fp) {
            fp = fopen(DATA_FILE.c_str(), "wb");
            if (fp) fclose(fp);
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

    initDataFile();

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

    // Save all indices
    for (int i = 0; i < NUM_BUCKETS; i++) {
        if (indices_loaded[i]) {
            saveBucketIndex(i);
        }
    }

    closeDataFile();

    return 0;
}
