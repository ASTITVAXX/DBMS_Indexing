#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <list>
#include <unordered_map>

using namespace std;

// Metrics tracking
int seekCount = 0;
int transferCount = 0;
int currentBlock = -1;

class HashIndex {
private:
    struct Bucket {
        vector<int> keys;
        int overflowBlock = -1;
    };

    vector<Bucket> buckets;
    int numBuckets;
    int blockCapacity;
    
public:
    HashIndex(int bucketsNum, int capacity) 
        : numBuckets(bucketsNum), blockCapacity(capacity) {
        buckets.resize(numBuckets);
    }

    // Simulate disk access operation
    void diskAccess(int blockNum) {
        transferCount++;
        if (blockNum != currentBlock && blockNum != currentBlock + 1) {
            seekCount++;
        }
        currentBlock = blockNum;
    }

    // Hash function using modulo (static hashing)
    // Use abs to handle negative keys safely
    int hashFunction(int key) {
        return ((key % numBuckets) + numBuckets) % numBuckets;
    }

    // Insert key with overflow handling
    void insert(int key) {
        int bucketIdx = hashFunction(key);
        Bucket& primary = buckets[bucketIdx];
        
        // Check primary bucket
        if (primary.keys.size() < blockCapacity) {
            primary.keys.push_back(key);
            diskAccess(bucketIdx);
            return; 
        }

        // Handle overflow
        int currentBlock = bucketIdx;
        while (buckets[currentBlock].overflowBlock != -1) {
            currentBlock = buckets[currentBlock].overflowBlock;
            diskAccess(currentBlock);
        }

        if (buckets[currentBlock].keys.size() < blockCapacity) {
            buckets[currentBlock].keys.push_back(key);
            diskAccess(currentBlock);
        } else {
            // Create new overflow block
            Bucket newBucket;
            newBucket.keys.push_back(key);
            buckets.push_back(newBucket);
            buckets[currentBlock].overflowBlock = buckets.size() - 1;
            diskAccess(buckets.size() - 1);
        }
    }

    // Search for key with metrics
    pair<bool, int> search(int key) {
        int operations = 0;
        int bucketIdx = hashFunction(key);
        int cur = bucketIdx;   // renamed to avoid shadowing global currentBlock

        do {
            // bounds check — overflow blocks extend beyond numBuckets
            if (cur < 0 || cur >= (int)buckets.size()) break;

            operations++;
            diskAccess(cur);

            for (int k : buckets[cur].keys) {
                if (k == key) return {true, operations};
            }

            cur = buckets[cur].overflowBlock;
        } while (cur != -1);

        return {false, operations};
    }

    // Print index structure
    void printStructure() {
        for (int i = 0; i < numBuckets; ++i) {
            cout << "Bucket " << i << ": [";
            for (int k : buckets[i].keys) cout << k << " ";
            cout << "]";
            
            int overflow = buckets[i].overflowBlock;
            while (overflow != -1) {
                cout << " -> Overflow " << overflow << ": [";
                for (int k : buckets[overflow].keys) cout << k << " ";
                cout << "]";
                overflow = buckets[overflow].overflowBlock;
            }
            cout << endl;
        }
    }
};

// Read data.txt and return int_keys
vector<int> loadData(const string& filename) {
    ifstream fin(filename);
    if (!fin) {
        cerr << "Error: cannot open " << filename << "\n";
        exit(1);
    }
    vector<int> keys;
    string line;
    while (getline(fin, line)) {
        if (line.empty() || line[0] == '#') continue;  // skip comments
        istringstream ss(line);
        int rowId, key, value;
        string category;
        ss >> rowId >> key >> value >> category;
        keys.push_back(key);
    }
    return keys;
}

int main() {
    // Load data from generator output
    vector<int> data = loadData("data.txt");
    int n = data.size();

    // Scale buckets to data size: ~n/3 buckets so avg load ~3 keys/bucket
    int numBuckets   = max(5, n / 3);
    int blockCapacity = 3;

    cout << "=== Hash Index ===\n";
    cout << "Records loaded : " << n << "\n";
    cout << "Buckets        : " << numBuckets << "\n";
    cout << "Block capacity : " << blockCapacity << "\n\n";

    HashIndex hi(numBuckets, blockCapacity);
    for (int k : data)
        hi.insert(k);

    cout << "Index Structure:\n";
    hi.printStructure();

    // Reset metrics before queries
    seekCount = transferCount = 0;
    currentBlock = -1;

    // Equality search: search for first key (guaranteed hit) and a missing key
    int searchKey1 = data[0];
    int searchKey2 = -999;   // guaranteed miss

    auto r1 = hi.search(searchKey1);
    auto r2 = hi.search(searchKey2);

    cout << "\n--- Equality Query Results ---\n";
    cout << "Search " << searchKey1 << ": "
         << (r1.first ? "FOUND" : "NOT FOUND")
         << "  (blocks checked: " << r1.second << ")\n";
    cout << "Search " << searchKey2 << ": "
         << (r2.first ? "FOUND" : "NOT FOUND")
         << "  (blocks checked: " << r2.second << ")\n";

    cout << "\n--- Metrics (queries only) ---\n";
    cout << "Total seeks    : " << seekCount     << "\n";
    cout << "Total transfers: " << transferCount << "\n";

    return 0;
}