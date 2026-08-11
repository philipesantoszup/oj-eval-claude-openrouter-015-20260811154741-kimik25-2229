#include <bits/stdc++.h>
using namespace std;

const int NUM_FILES = 16;
const string FILE_PREFIX = "db_";

inline size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_FILES;
}

inline string getFilename(size_t idx) {
    return FILE_PREFIX + to_string(idx) + ".dat";
}

// In-memory cache for recent find operations
// Maps key -> sorted list of values
// This helps when there are repeated finds on the same key
unordered_map<string, vector<int>> cache;
const size_t CACHE_SIZE_LIMIT = 5000;

void clearCacheIfNeeded() {
    if (cache.size() > CACHE_SIZE_LIMIT) {
        cache.clear();
    }
}

void insert(const string& index, int value) {
    // Invalidate cache for this key
    cache.erase(index);

    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    FILE* fp = fopen(filename.c_str(), "ab");
    if (!fp) {
        fp = fopen(filename.c_str(), "wb");
        if (!fp) return;
    }

    bool deleted = false;
    int keyLen = index.length();

    fwrite(&deleted, 1, 1, fp);
    fwrite(&keyLen, sizeof(int), 1, fp);
    fwrite(index.c_str(), 1, keyLen, fp);
    fwrite(&value, sizeof(int), 1, fp);

    fclose(fp);
}

void deleteEntry(const string& index, int value) {
    // Invalidate cache for this key
    cache.erase(index);

    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    FILE* fp = fopen(filename.c_str(), "r+b");
    if (!fp) return;

    long long pos = 0;
    bool deleted;
    int keyLen;
    string key;
    int val;

    while (true) {
        pos = ftell(fp);

        if (fread(&deleted, 1, 1, fp) != 1) break;
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        key.resize(keyLen);
        if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;
        if (fread(&val, sizeof(int), 1, fp) != 1) break;

        if (!deleted && key == index && val == value) {
            deleted = true;
            fseek(fp, pos, SEEK_SET);
            fwrite(&deleted, 1, 1, fp);
            fclose(fp);
            return;
        }
    }

    fclose(fp);
}

void find(const string& index) {
    // Check cache first
    auto cacheIt = cache.find(index);
    if (cacheIt != cache.end()) {
        const auto& values = cacheIt->second;
        if (values.empty()) {
            cout << "null\n";
        } else {
            for (size_t i = 0; i < values.size(); i++) {
                if (i > 0) cout << ' ';
                cout << values[i];
            }
            cout << '\n';
        }
        return;
    }

    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    FILE* fp = fopen(filename.c_str(), "rb");
    if (!fp) {
        cout << "null\n";
        return;
    }

    vector<int> values;
    values.reserve(64);

    bool deleted;
    int keyLen;
    string key;
    int val;

    while (true) {
        if (fread(&deleted, 1, 1, fp) != 1) break;
        if (fread(&keyLen, sizeof(int), 1, fp) != 1) break;

        key.resize(keyLen);
        if (fread(&key[0], 1, keyLen, fp) != (size_t)keyLen) break;
        if (fread(&val, sizeof(int), 1, fp) != 1) break;

        if (!deleted && key == index) {
            values.push_back(val);
        }
    }

    fclose(fp);

    sort(values.begin(), values.end());

    // Store in cache
    clearCacheIfNeeded();
    cache[index] = values;

    if (values.empty()) {
        cout << "null\n";
    } else {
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

    // Check and create files if they don't exist
    for (int i = 0; i < NUM_FILES; i++) {
        string filename = getFilename(i);
        FILE* fp = fopen(filename.c_str(), "rb");
        if (!fp) {
            fp = fopen(filename.c_str(), "wb");
            if (fp) fclose(fp);
        } else {
            fclose(fp);
        }
    }

    int n;
    cin >> n;

    string cmd, index;
    int value;

    for (int i = 0; i < n; i++) {
        cin >> cmd;

        if (cmd == "insert") {
            cin >> index >> value;
            insert(index, value);
        } else if (cmd == "delete") {
            cin >> index >> value;
            deleteEntry(index, value);
        } else if (cmd == "find") {
            cin >> index;
            find(index);
        }
    }

    return 0;
}
