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

// LRU Cache entry
struct CacheEntry {
    vector<pair<int, long long>> values;
    list<string>::iterator lru_it;
};

// Global cache with LRU eviction
unordered_map<string, CacheEntry> global_cache;
list<string> lru_list;
const size_t GLOBAL_CACHE_LIMIT = 8192; // Cache more entries

FILE* data_fp = nullptr;

void evictIfNeeded() {
    while (global_cache.size() > GLOBAL_CACHE_LIMIT && !lru_list.empty()) {
        string key_to_evict = lru_list.back();
        global_cache.erase(key_to_evict);
        lru_list.pop_back();
    }
}

void touchKey(const string& key) {
    auto it = global_cache.find(key);
    if (it != global_cache.end()) {
        // Move to front
        lru_list.erase(it->second.lru_it);
        lru_list.push_front(key);
        it->second.lru_it = lru_list.begin();
    }
}

void loadFromIndex(int bucket, const string& key) {
    if (global_cache.find(key) != global_cache.end()) {
        touchKey(key);
        return;
    }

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

        string fileKey(keyLen, '\0');
        if (fread(&fileKey[0], 1, keyLen, fp) != (size_t)keyLen) break;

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

        if (fileKey == key) {
            evictIfNeeded();
            lru_list.push_front(key);
            global_cache[key] = {std::move(values), lru_list.begin()};
            fclose(fp);
            return;
        }
    }

    fclose(fp);
}

void saveIndices() {
    // Group entries by bucket
    vector<vector<pair<string, vector<pair<int, long long>>>>> bucket_entries(NUM_BUCKETS);

    for (const auto& [key, entry] : global_cache) {
        int bucket = hashIndex(key);
        bucket_entries[bucket].push_back({key, entry.values});
    }

    // Also need to save keys that are not in cache but were in index file
    // For simplicity, we load all existing indices, merge with cache, and save
    for (int bucket = 0; bucket < NUM_BUCKETS; bucket++) {
        string idxFile = getIndexFilename(bucket);

        // Load existing
        unordered_map<string, vector<pair<int, long long>>> all_entries;

        FILE* fp = fopen(idxFile.c_str(), "rb");
        if (fp) {
            int num_keys;
            if (fread(&num_keys, sizeof(int), 1, fp) == 1) {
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

                    all_entries[key] = std::move(values);
                }
            }
            fclose(fp);
        }

        // Merge with cache
        for (const auto& [key, entry] : global_cache) {
            if (hashIndex(key) == bucket) {
                all_entries[key] = entry.values;
            }
        }

        // Save
        fp = fopen(idxFile.c_str(), "wb");
        if (fp) {
            int num_keys = all_entries.size();
            fwrite(&num_keys, sizeof(int), 1, fp);

            for (const auto& [key, values] : all_entries) {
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

    auto cache_it = global_cache.find(key);
    if (cache_it == global_cache.end()) {
        loadFromIndex(bucket, key);
        cache_it = global_cache.find(key);
    } else {
        touchKey(key);
    }

    vector<pair<int, long long>>* entries;
    if (cache_it == global_cache.end()) {
        evictIfNeeded();
        lru_list.push_front(key);
        global_cache[key] = {vector<pair<int, long long>>(), lru_list.begin()};
        entries = &global_cache[key].values;
    } else {
        entries = &cache_it->second.values;
        // Check if exists
        for (const auto& [v, p] : *entries) {
            if (v == value) return;
        }
    }

    initDataFile();
    fseek(data_fp, 0, SEEK_END);
    long long pos = ftell(data_fp);

    int keyLen = key.length();
    fwrite(&keyLen, sizeof(int), 1, data_fp);
    fwrite(key.c_str(), 1, keyLen, data_fp);
    fwrite(&value, sizeof(int), 1, data_fp);

    // Insert sorted
    auto it = entries->begin();
    while (it != entries->end() && it->first < value) ++it;
    entries->insert(it, {value, pos});
}

void deleteEntry(const string& key, int value) {
    int bucket = hashIndex(key);

    auto cache_it = global_cache.find(key);
    if (cache_it == global_cache.end()) {
        loadFromIndex(bucket, key);
        cache_it = global_cache.find(key);
    } else {
        touchKey(key);
    }

    if (cache_it == global_cache.end()) return;

    auto& entries = cache_it->second.values;
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (it->first == value) {
            initDataFile();
            fseek(data_fp, it->second, SEEK_SET);
            int keyLen = -1;
            fwrite(&keyLen, sizeof(int), 1, data_fp);

            entries.erase(it);
            if (entries.empty()) {
                global_cache.erase(cache_it);
                lru_list.remove(key);
            }
            return;
        }
    }
}

void find(const string& key) {
    int bucket = hashIndex(key);

    auto cache_it = global_cache.find(key);
    if (cache_it == global_cache.end()) {
        loadFromIndex(bucket, key);
        cache_it = global_cache.find(key);
    } else {
        touchKey(key);
    }

    if (cache_it == global_cache.end() || cache_it->second.values.empty()) {
        cout << "null\n";
        return;
    }

    const auto& entries = cache_it->second.values;

    initDataFile();

    bool first = true;
    for (const auto& [val, pos] : entries) {
        fseek(data_fp, pos, SEEK_SET);
        int keyLen;
        if (fread(&keyLen, sizeof(int), 1, data_fp) == 1 && keyLen > 0) {
            if (!first) cout << ' ';
            cout << val;
            first = false;
        }
    }

    if (first) {
        cout << "null";
    }
    cout << '\n';
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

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

    saveIndices();

    if (data_fp) {
        fclose(data_fp);
    }

    return 0;
}
