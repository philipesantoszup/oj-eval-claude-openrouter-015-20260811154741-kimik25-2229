#include <bits/stdc++.h>
using namespace std;

const int NUM_FILES = 16;
const string FILE_PREFIX = "db_";
const int CACHE_SIZE = 4096; // Fixed cache size

inline size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_FILES;
}

inline string getFilename(size_t idx) {
    return FILE_PREFIX + to_string(idx) + ".dat";
}

// Simple fixed-size cache: key -> vector of values
// Uses linear probing for collision resolution
struct CacheEntry {
    string key;
    vector<int> values;
    bool occupied = false;
};

CacheEntry cache[CACHE_SIZE];
FILE* fps[NUM_FILES] = {nullptr};

FILE* getFp(int idx) {
    if (!fps[idx]) {
        string fname = getFilename(idx);
        fps[idx] = fopen(fname.c_str(), "r+b");
        if (!fps[idx]) {
            fps[idx] = fopen(fname.c_str(), "w+b");
        }
    }
    return fps[idx];
}

// Hash function for cache indexing
size_t cacheHash(const string& s) {
    return hash<string>{}(s) % CACHE_SIZE;
}

// Find in cache, returns nullptr if not found
vector<int>* findInCache(const string& key) {
    size_t h = cacheHash(key);
    for (int i = 0; i < CACHE_SIZE; i++) {
        size_t idx = (h + i) % CACHE_SIZE;
        if (!cache[idx].occupied) return nullptr;
        if (cache[idx].key == key) return &cache[idx].values;
    }
    return nullptr;
}

// Insert into cache (evicts if necessary)
void insertIntoCache(const string& key, const vector<int>& values) {
    size_t h = cacheHash(key);
    for (int i = 0; i < CACHE_SIZE; i++) {
        size_t idx = (h + i) % CACHE_SIZE;
        if (!cache[idx].occupied || cache[idx].key == key) {
            cache[idx].key = key;
            cache[idx].values = values;
            cache[idx].occupied = true;
            return;
        }
    }
    // Cache full, evict first slot in chain
    cache[h].key = key;
    cache[h].values = values;
    cache[h].occupied = true;
}

// Remove from cache
void removeFromCache(const string& key) {
    size_t h = cacheHash(key);
    for (int i = 0; i < CACHE_SIZE; i++) {
        size_t idx = (h + i) % CACHE_SIZE;
        if (!cache[idx].occupied) return;
        if (cache[idx].key == key) {
            cache[idx].occupied = false;
            cache[idx].values.clear();
            cache[idx].values.shrink_to_fit();
            return;
        }
    }
}

void scanFileAndCache(int fileIdx, const string& targetKey) {
    FILE* fp = getFp(fileIdx);
    if (!fp) return;

    fseek(fp, 0, SEEK_SET);
    bool deleted;
    int keyLen;
    string curKey;
    int curVal;

    vector<int> values;

    while (fread(&deleted, 1, 1, fp) == 1) {
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        curKey.resize(keyLen);
        if (fread(&curKey[0], 1, keyLen, fp) != (size_t)keyLen) break;
        if (fread(&curVal, sizeof(int), 1, fp) != 1) break;

        if (!deleted && curKey == targetKey) {
            values.push_back(curVal);
        }
    }

    sort(values.begin(), values.end());
    insertIntoCache(targetKey, values);
}

void insert(const string& key, int value) {
    // Check cache first
    vector<int>* cached = findInCache(key);
    if (cached) {
        auto it = lower_bound(cached->begin(), cached->end(), value);
        if (it != cached->end() && *it == value) return; // Already exists
        cached->insert(it, value);
    }

    int idx = hashIndex(key);
    FILE* fp = getFp(idx);
    if (!fp) return;

    // Append to file
    fseek(fp, 0, SEEK_END);
    bool deleted = false;
    int keyLen = key.length();
    fwrite(&deleted, 1, 1, fp);
    fwrite(&keyLen, sizeof(int), 1, fp);
    fwrite(key.c_str(), 1, keyLen, fp);
    fwrite(&value, sizeof(int), 1, fp);
}

void deleteEntry(const string& key, int value) {
    // Update cache if present
    vector<int>* cached = findInCache(key);
    if (cached) {
        auto it = lower_bound(cached->begin(), cached->end(), value);
        if (it != cached->end() && *it == value) {
            cached->erase(it);
            if (cached->empty()) {
                removeFromCache(key);
            }
        }
    }

    int idx = hashIndex(key);
    FILE* fp = getFp(idx);
    if (!fp) return;

    fseek(fp, 0, SEEK_SET);
    long long pos;
    bool deleted;
    int keyLen;
    string curKey;
    int curVal;

    while (true) {
        pos = ftell(fp);
        if (fread(&deleted, 1, 1, fp) != 1) break;
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        curKey.resize(keyLen);
        if (fread(&curKey[0], 1, keyLen, fp) != (size_t)keyLen) break;
        if (fread(&curVal, sizeof(int), 1, fp) != 1) break;

        if (!deleted && curKey == key && curVal == value) {
            deleted = true;
            fseek(fp, pos, SEEK_SET);
            fwrite(&deleted, 1, 1, fp);
            return;
        }
    }
}

void find(const string& key) {
    // Check cache first
    vector<int>* cached = findInCache(key);
    if (cached) {
        if (cached->empty()) {
            cout << "null\n";
        } else {
            for (size_t i = 0; i < cached->size(); i++) {
                if (i > 0) cout << ' ';
                cout << (*cached)[i];
            }
            cout << '\n';
        }
        return;
    }

    int idx = hashIndex(key);
    scanFileAndCache(idx, key);

    cached = findInCache(key);
    if (!cached || cached->empty()) {
        cout << "null\n";
    } else {
        for (size_t i = 0; i < cached->size(); i++) {
            if (i > 0) cout << ' ';
            cout << (*cached)[i];
        }
        cout << '\n';
    }
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // Create files if they don't exist
    for (int i = 0; i < NUM_FILES; i++) {
        string fname = getFilename(i);
        FILE* fp = fopen(fname.c_str(), "rb");
        if (!fp) {
            fp = fopen(fname.c_str(), "wb");
            if (fp) fclose(fp);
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

    // Close all files
    for (int i = 0; i < NUM_FILES; i++) {
        if (fps[i]) {
            fclose(fps[i]);
            fps[i] = nullptr;
        }
    }

    return 0;
}
