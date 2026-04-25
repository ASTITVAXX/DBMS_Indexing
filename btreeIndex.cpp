#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <climits>
#include <cmath>
#include <queue>
#include <algorithm>

using namespace std;

// Global disk access tracking
int seekCount = 0;
int transferCount = 0;
int currentBlock = -1;
int globalBlockID = 0;

void diskAccess(int blockNum) {
    transferCount++;
    if (currentBlock == -1 || (blockNum != currentBlock && blockNum != currentBlock + 1)) {
        seekCount++;
    }
    currentBlock = blockNum;
}

// Node structure
struct BPlusNode {
    bool isLeaf;
    vector<int> keys;
    vector<BPlusNode*> children;                // for internal nodes
    vector<pair<int, int>> keyValuePairs;       // for leaf nodes
    BPlusNode* next;                            // for leaf chaining
    int blockID;

    BPlusNode(bool leaf) : isLeaf(leaf), next(nullptr) {
        blockID = globalBlockID++;
    }
};

class BPlusTree {
private:
    BPlusNode* root;
    int order;

    void splitChild(BPlusNode* parent, int index, BPlusNode* child) {
        BPlusNode* newChild = new BPlusNode(child->isLeaf);
        diskAccess(child->blockID);

        int mid = order;

        if (child->isLeaf) {
            newChild->keyValuePairs.assign(child->keyValuePairs.begin() + mid,
                                           child->keyValuePairs.end());
            child->keyValuePairs.resize(mid);

            newChild->next = child->next;
            child->next = newChild;

            // Sync keys vectors for BOTH halves
            newChild->keys.clear();
            for (auto& kv : newChild->keyValuePairs)
                newChild->keys.push_back(kv.first);

            child->keys.clear();                          // ← was missing
            for (auto& kv : child->keyValuePairs)
                child->keys.push_back(kv.first);

            parent->keys.insert(parent->keys.begin() + index,
                                newChild->keyValuePairs[0].first);
        } else {
            newChild->keys.assign(child->keys.begin() + mid + 1, child->keys.end());
            newChild->children.assign(child->children.begin() + mid + 1,
                                      child->children.end());

            int promotedKey = child->keys[mid];

            child->keys.resize(mid);
            child->children.resize(mid + 1);

            parent->keys.insert(parent->keys.begin() + index, promotedKey);
        }

        parent->children.insert(parent->children.begin() + index + 1, newChild);
    }

    void insertNonFull(BPlusNode* node, int key, int value) {
        diskAccess(node->blockID);

        if (node->isLeaf) {
            // upper_bound so duplicates insert after existing same-key entries
            auto pos = upper_bound(node->keyValuePairs.begin(),
                                   node->keyValuePairs.end(),
                                   make_pair(key, INT_MAX));
            node->keyValuePairs.insert(pos, {key, value});

            node->keys.clear();
            for (auto& kv : node->keyValuePairs)
                node->keys.push_back(kv.first);
        } else {
            int i = (int)(upper_bound(node->keys.begin(), node->keys.end(), key)
                          - node->keys.begin());

            // clamp to valid child range
            if (i >= (int)node->children.size())
                i = (int)node->children.size() - 1;

            BPlusNode* child = node->children[i];
            if ((int)child->keys.size() == order * 2) {
                splitChild(node, i, child);
                // after split, re-check which child to follow
                if (i < (int)node->keys.size() && key > node->keys[i])
                    i++;
                // clamp again after possible increment
                if (i >= (int)node->children.size())
                    i = (int)node->children.size() - 1;
            }
            insertNonFull(node->children[i], key, value);
        }
    }

public:
    BPlusTree(int C, int gamma, int eta) {
        root = new BPlusNode(true);
        order = (C - eta) / (2 * (gamma + eta));
        cout << "Calculated order: " << order << endl;
    }

    void insert(int key, int value) {
        if ((int)root->keys.size() == order*2) {
            BPlusNode* newRoot = new BPlusNode(false);
            newRoot->children.push_back(root);
            splitChild(newRoot, 0, root);
            root = newRoot;
        }
        insertNonFull(root, key, value);
    }

    bool search(int key, int& valueOut) {
        BPlusNode* curr = root;
        while (!curr->isLeaf) {
            diskAccess(curr->blockID);
            int i = upper_bound(curr->keys.begin(), curr->keys.end(), key) - curr->keys.begin();
            curr = curr->children[i];
        }

        diskAccess(curr->blockID);
        for (auto& kv : curr->keyValuePairs) {
            if (kv.first == key) {
                valueOut = kv.second;
                return true;
            }
        }
        return false;
    }

    void searchLessThan(int value, vector<int>& result) {
        BPlusNode* curr = root;
    
        // Go to the leftmost leaf (first block)
        while (!curr->isLeaf) {
            diskAccess(curr->blockID);
            curr = curr->children[0];
        }
    
        // Traverse until value is passed
        while (curr != nullptr) {
            diskAccess(curr->blockID);
            for (auto& kv : curr->keyValuePairs) {
                if (kv.first < value) {
                    result.push_back(kv.second);
                } else {
                    return; // Early exit once we cross the threshold
                }
            }
            curr = curr->next;
        }
    }
    

    void searchGreaterThan(int value, vector<int>& result) {
        BPlusNode* curr = root;

        // Traverse to the appropriate leaf node where the value might exist
        while (!curr->isLeaf) {
            diskAccess(curr->blockID);
            int i = upper_bound(curr->keys.begin(), curr->keys.end(), value) - curr->keys.begin();
            curr = curr->children[i];
        }

        // Traverse the leaf nodes starting from the found node
        while (curr != nullptr) {
            diskAccess(curr->blockID);
            for (auto& kv : curr->keyValuePairs) {
                if (kv.first > value) {
                    result.push_back(kv.second);
                }
            }
            curr = curr->next;
        }
    }
    

    void printTree() {
        queue<BPlusNode*> q;
        q.push(root);
        cout << "\nTree Structure:\n";

        while (!q.empty()) {
            int levelSize = q.size();
            while (levelSize--) {
                BPlusNode* node = q.front(); q.pop();
                if (node->isLeaf) {
                    cout << "[";
                    for (auto& kv : node->keyValuePairs) cout << kv.first << ":" << kv.second << " ";
                    cout << "]";
                } else {
                    cout << "<";
                    for (int k : node->keys) cout << k << " ";
                    cout << ">";
                    for (auto child : node->children) q.push(child);
                }
                cout << "  ";
            }
            cout << endl;
        }
    }

    int calculateHeight() {
        int height = 0;
        BPlusNode* curr = root;
        while (curr && !curr->isLeaf) {
            height++;
            curr = curr->children[0];
        }
        return height + 1; // include leaf level
    }

    void resetDiskMetrics() {
        seekCount = transferCount = 0;
        currentBlock = -1;
    }

    pair<int, int> getDiskMetrics() {
        return {seekCount, transferCount};
    }
};

// Read data.txt and return {int_key, value} pairs
vector<pair<int,int>> loadData(const string& filename) {
    ifstream fin(filename);
    if (!fin) {
        cerr << "Error: cannot open " << filename << "\n";
        exit(1);
    }
    vector<pair<int,int>> data;
    string line;
    while (getline(fin, line)) {
        if (line.empty() || line[0] == '#') continue;
        istringstream ss(line);
        int rowId, key, value;
        string category;
        ss >> rowId >> key >> value >> category;
        data.push_back({key, value});
    }
    return data;
}

int main() {
    vector<pair<int,int>> data = loadData("data.txt");
    int n = data.size();

    // Block parameters
    int C     = 512;   // block size in bytes
    int gamma = 4;     // key size
    int eta   = 8;     // pointer size

    cout << "=== B+ Tree Index ===\n";
    cout << "Records loaded: " << n << "\n" << flush;

    BPlusTree tree(C, gamma, eta);
    for (int i = 0; i < (int)data.size(); i++) {
        tree.insert(data[i].first, data[i].second);
        if (i % 10 == 9) cout << "Inserted " << i+1 << " records...\n" << flush;
    }
    cout << "All inserts done.\n" << flush;

    tree.printTree();
    cout << "\nHeight of B+ Tree: " << tree.calculateHeight() << "\n";

    auto ins = tree.getDiskMetrics();
    cout << "\n--- Insertion Metrics ---\n";
    cout << "Seeks    : " << ins.first  << "\n";
    cout << "Transfers: " << ins.second << "\n";

    // Pick query threshold as the median key
    vector<int> keys;
    for (auto& kv : data) keys.push_back(kv.first);
    sort(keys.begin(), keys.end());
    int threshold = keys[n / 2];

    // --- Less-than query ---
    tree.resetDiskMetrics();
    vector<int> ltResult;
    tree.searchLessThan(threshold, ltResult);
    auto ltM = tree.getDiskMetrics();
    cout << "\n--- Range Query: key < " << threshold << " ---\n";
    cout << "Matching records: " << ltResult.size() << "\n";
    cout << "Seeks    : " << ltM.first  << "\n";
    cout << "Transfers: " << ltM.second << "\n";

    // --- Greater-than query ---
    tree.resetDiskMetrics();
    vector<int> gtResult;
    tree.searchGreaterThan(threshold, gtResult);
    auto gtM = tree.getDiskMetrics();
    cout << "\n--- Range Query: key > " << threshold << " ---\n";
    cout << "Matching records: " << gtResult.size() << "\n";
    cout << "Seeks    : " << gtM.first  << "\n";
    cout << "Transfers: " << gtM.second << "\n";

    // --- Equality query ---
    tree.resetDiskMetrics();
    int searchKey = data[0].first;   // first key — guaranteed hit
    int val;
    bool found = tree.search(searchKey, val);
    auto eqM = tree.getDiskMetrics();
    cout << "\n--- Equality Query: key = " << searchKey << " ---\n";
    cout << (found ? "FOUND, value = " + to_string(val) : "NOT FOUND") << "\n";
    cout << "Seeks    : " << eqM.first  << "\n";
    cout << "Transfers: " << eqM.second << "\n";

    return 0;
}