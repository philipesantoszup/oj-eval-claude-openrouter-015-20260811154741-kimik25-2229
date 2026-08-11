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

// Only cache currently accessed bucket's index in memory
// Each entry: key -> sorted vector of (value, position)
unordered_map<string, vector<pair<int, long long>>>* cur_cache = nullptr;
int cur_bucket = -1;
bool cache_dirty = false;

FILE* data_fp = nullptr;

void closeCache() {
    if (cur_cache && cache_dirty && cur_bucket >= 0) {
        string idxFile = getIndexFilename(cur_bucket);
        FILE* fp = fopen(idxFile.c_str(), "wb");
        if (fp) {
            int num_keys = cur_cache->size();
            fwrite(&num_keys, sizeof(int), 1, fp);

            for (const auto& [key, values] : *cur_cache) {
                int keyLen = key.length();
                fwrite(&keyLen, sizeof(int), 1, fp);
                fwrite(key.c_str(), 1, keyLen, fp);

                int num_values = values.size();
                fwrite(&num_values, sizeof(int), 1, fp);

                for (const auto& [val, pos] : values) {
                    fwrite(&val, sizeof(int), 1, fp);
                    fwrite(&pos, sizeof(long long), 1, fp);
                }
            }
            fclose(fp);
        }
    }
    delete cur_cache;
    cur_cache = nullptr;
    cur_bucket = -1;
    cache_dirty = false;
}

void loadCache(int bucket) {
    if (cur_bucket == bucket) return;

    closeCache();

    cur_cache = new unordered_map<string, vector<pair<int, long long>>>();
    cur_bucket = bucket;
    cache_dirty = false;

    string idxFile = getIndexFilename(bucket);
    FILE* fp = fopen(idxFile.c_str(), "rb");
    if (!fp) return;

    int num_keys;
    if (fread(&num_keys, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        return;
    }

    for (int i = 0; i < num_keys; i++) {
        int keyLen;
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        string key(keyLen, '\0');
        if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;

        int num_values;
        if (fread(&num_values, sizeof(int), 1, fp) != 1) break;

        vector<pair<int, long long>> values;
        values.reserve(num_values);

        for (int j = 0; j < num_values; j++) {
            int val;
            long long pos;
            if (fread(&val, sizeof(int), 1, fp) != 1) break;
            if (fread(&pos, sizeof(long long), 1, fp) != 1) break;
            values.push_back({val, pos});
        }

        (*cur_cache)[key] = std::move(values);
    }

    fclose(fp);
}

void initDataFile() {
    if (!data_fp) {
        data_fp = fopen(DATA_FILE.c_str(), "a+b");
        if (!data_fp) {
            data_fp = fopen(DATA_FILE.c_str(), "w+b");
        }
    }
}

void insert(const string& key, int value) {
    int bucket = hashIndex(key);
    loadCache(bucket);

    auto& entries = (*cur_cache)[key];

    // Check if value already exists
    for (const auto& [v, p] : entries) {
        if (v == value) return;
    }

    // Append to data file
    initDataFile();
    fseek(data_fp, 0, SEEK_END);
    long long pos = ftell(data_fp);

    int keyLen = key.length();
    fwrite(&keyLen, sizeof(int), 1, data_fp);
    fwrite(key.c_str(), 1, keyLen, data_fp);
    fwrite(&value, sizeof(int), 1, data_fp);

    entries.push_back({value, pos});

    // Keep entries sorted by value
    for (int i = (int)entries.size() - 2; i >= 0; i--) {
        if (entries[i].first > entries[i+1].first) {
            swap(entries[i], entries[i+1]);
        } else {
            break;
        }
    }

    cache_dirty = true;
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);
    loadCache(bucket);

    auto it = cur_cache->find(key);
    if (it == cur_cache->end()) return;

    auto& entries = it->second;
    for (auto vit = entries.begin(); vit != entries.end(); ++vit) {
        if (vit->first == value) {
            // Mark as deleted in data file
            initDataFile();
            fseek(data_fp, vit->second, SEEK_SET);
            int keyLen = -1;
            fwrite(&keyLen, sizeof(int), 1, data_fp);

            entries.erase(vit);
            if (entries.empty()) {
                cur_cache->erase(it);
            }

            cache_dirty = true;
            return;
        }
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);
    loadCache(bucket);

    auto it = cur_cache->find(key);
    if (it == cur_cache->end() || it->second.empty()) {
        cout << "null\n";
        return;
    }

    const auto& entries = it->second;

    // Verify entries are not deleted
    vector<int> values;
    values.reserve(entries.size());

    initDataFile();

    for (const auto& [val, pos] : entries) {
        fseek(data_fp, pos, SEEK_SET);
        int keyLen;
        if (fread(&keyLen, sizeof(int), 1, data_fp) == 1 && keyLen > 0) {
            values.push_back(val);
        }
    }

    if (values.empty()) {
        cout << "null\n";
    } else {
        // Already sorted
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

    closeCache();
    if (data_fp) {
        fclose(data_fp);
        data_fp = nullptr;
    }

    return 0;
}
