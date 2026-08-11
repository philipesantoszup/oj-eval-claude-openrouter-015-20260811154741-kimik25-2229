#include <bits/stdc++.h>
using namespace std;

const int NUM_FILES = 16;
const string FILE_PREFIX = "db_";

size_t hashIndex(const string& s) {
    return hash<string>{}(s) % NUM_FILES;
}

string getFilename(size_t idx) {
    return FILE_PREFIX + to_string(idx) + ".dat";
}

struct Record {
    bool deleted;
    int keyLen;
    string key;
    int value;
};

void insert(const string& index, int value) {
    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    ofstream ofs(filename, ios::binary | ios::app);
    if (!ofs) {
        cerr << "Failed to open file for writing: " << filename << endl;
        return;
    }

    bool deleted = false;
    int keyLen = index.length();

    ofs.write(reinterpret_cast<const char*>(&deleted), sizeof(deleted));
    ofs.write(reinterpret_cast<const char*>(&keyLen), sizeof(keyLen));
    ofs.write(index.c_str(), keyLen);
    ofs.write(reinterpret_cast<const char*>(&value), sizeof(value));

    ofs.close();
}

void deleteEntry(const string& index, int value) {
    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    fstream fs(filename, ios::binary | ios::in | ios::out);
    if (!fs) {
        return;
    }

    streampos pos;
    bool deleted;
    int keyLen;
    string key;
    int val;

    while (true) {
        pos = fs.tellg();

        fs.read(reinterpret_cast<char*>(&deleted), sizeof(deleted));
        if (!fs) break;

        fs.read(reinterpret_cast<char*>(&keyLen), sizeof(keyLen));
        if (!fs) break;

        key.resize(keyLen);
        fs.read(&key[0], keyLen);
        if (!fs) break;

        fs.read(reinterpret_cast<char*>(&val), sizeof(val));
        if (!fs) break;

        if (!deleted && key == index && val == value) {
            deleted = true;
            fs.seekp(pos);
            fs.write(reinterpret_cast<const char*>(&deleted), sizeof(deleted));
            fs.close();
            return;
        }
    }

    fs.close();
}

void find(const string& index) {
    size_t fileIdx = hashIndex(index);
    string filename = getFilename(fileIdx);

    vector<int> values;
    values.reserve(64);

    ifstream ifs(filename, ios::binary);
    if (!ifs) {
        cout << "null\n";
        return;
    }

    bool deleted;
    int keyLen;
    string key;
    int val;

    while (true) {
        ifs.read(reinterpret_cast<char*>(&deleted), sizeof(deleted));
        if (!ifs) break;

        ifs.read(reinterpret_cast<char*>(&keyLen), sizeof(keyLen));
        if (!ifs) break;

        key.resize(keyLen);
        ifs.read(&key[0], keyLen);
        if (!ifs) break;

        ifs.read(reinterpret_cast<char*>(&val), sizeof(val));
        if (!ifs) break;

        if (!deleted && key == index) {
            values.push_back(val);
        }
    }

    ifs.close();

    if (values.empty()) {
        cout << "null\n";
    } else {
        sort(values.begin(), values.end());
        for (size_t i = 0; i < values.size(); i++) {
            if (i > 0) cout << " ";
            cout << values[i];
        }
        cout << "\n";
    }
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // Check and create files if they don't exist
    for (int i = 0; i < NUM_FILES; i++) {
        string filename = getFilename(i);
        ifstream test(filename, ios::binary);
        if (!test) {
            ofstream create(filename, ios::binary);
            create.close();
        } else {
            test.close();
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
