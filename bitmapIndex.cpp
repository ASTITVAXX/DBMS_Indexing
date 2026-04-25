#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <unordered_map>
#include <set>
#include <string>

using namespace std;

// Metrics tracking
int seekCount = 0;
int transferCount = 0;
int currentBlock = 0;

// Simulate disk access operation - tracks sequential vs random access for both read and write
void diskAccess(int blockNum) {
    transferCount++;
    if (blockNum != currentBlock && blockNum != currentBlock + 1) {
        seekCount++;
        // cout << "  [Disk Seek] Moving to block " << blockNum << endl;
    }
    currentBlock = blockNum;
    // cout << (isWrite ? "  Writing" : "  Reading") << " block " << blockNum << endl;
}

// Simulate scanning all data blocks (once at the start)
void loadDataBlocks(int totalRows, int rowsPerBlock, int dataBlockStart = 0) {
    int totalBlocks = (totalRows + rowsPerBlock - 1) / rowsPerBlock;
    for (int i = 0; i < totalBlocks; i++) {
        diskAccess(dataBlockStart + i); // Ensure unique block number for data
    }
}



class BitmapIndex {
private:
    int numRows;             // Total records in table
    int bitsPerBlock;        // How many bits fit in one disk block
    int blocksPerBitmap;     // How many blocks needed per bitmap
    int dataBlockCount;      // Number of data blocks in the table
    
    // Maps column values to their bitmap blocks
    // Each bitmap is stored as vector of blocks, each block contains multiple bits
    unordered_map<string, vector<vector<bool>>> bitmaps;
    
    // Calculate which block contains a given row
    int getBlockForRow(int rowId) {
        return rowId / bitsPerBlock;
    }
    
    // Calculate position within a block for a given row
    int getPositionInBlock(int rowId) {
        return rowId % bitsPerBlock;
    }
    
    // Generate unique block number for each bitmap's blocks
    int getBitmapBlockId(const string& bitmap, int blockIdx) {
        size_t h = hash<string>{}(bitmap);
        return dataBlockCount + ((h % 1000) * blocksPerBitmap + blockIdx); // Shift to avoid overlap
    }
    
public:
    BitmapIndex(int rows, int blockSize, int dataBlocks) 
    : numRows(rows), bitsPerBlock(blockSize), dataBlockCount(dataBlocks) {
        blocksPerBitmap = (numRows + bitsPerBlock - 1) / bitsPerBlock;
    }
    
    // Create a bitmap for a column value
    void createBitmap(const string& columnValue) {
        if (bitmaps.find(columnValue) != bitmaps.end()) {
            cout << "Bitmap for " << columnValue << " already exists" << endl;
            return;
        }
        
        // Initialize bitmap with all blocks set to false
        vector<vector<bool>> bitmap(blocksPerBitmap, vector<bool>(bitsPerBlock, false));
        bitmaps[columnValue] = bitmap;
    }
    
    // Set bits in memory only, to be flushed later
    void setBitBuffered(const string& columnValue, int rowId, bool value) {
        if (bitmaps.find(columnValue) == bitmaps.end()) {
            createBitmap(columnValue);
        }

        int blockIdx = getBlockForRow(rowId);
        int position = getPositionInBlock(rowId);
        bitmaps[columnValue][blockIdx][position] = value;
    }

    // After all bits are set, flush to disk once per bitmap
    void flushBitmapToDisk(const string& columnValue) {
        for (int blockIdx = 0; blockIdx < blocksPerBitmap; blockIdx++) {
            int physicalBlockId = getBitmapBlockId(columnValue, blockIdx);
            diskAccess(physicalBlockId); // Simulate writing this bitmap block
        }
    }
    


    
    // Execute equality check (query a column for specific value)
    vector<bool> equalityQuery(const string& columnValue) {
        if (bitmaps.find(columnValue) == bitmaps.end()) {
            cerr << "Error: Bitmap for " << columnValue << " not found" << endl;
            return vector<bool>();
        }
    
        cout << "Executing equality query: " << columnValue << endl;
        vector<bool> result(numRows, false);
    
        for (int blockIdx = 0; blockIdx < blocksPerBitmap; blockIdx++) {
            int physicalBlockId = getBitmapBlockId(columnValue, blockIdx);
            diskAccess(physicalBlockId); // Simulate reading bitmap block
    
            for (int pos = 0; pos < bitsPerBlock; pos++) {
                int rowId = blockIdx * bitsPerBlock + pos;
                if (rowId < numRows) {
                    result[rowId] = bitmaps[columnValue][blockIdx][pos];
                }
            }
        }
    
        // Simulate accessing only those data blocks whose bits are 1
        unordered_map<int, bool> accessedBlocks;
        for (int rowId = 0; rowId < numRows; rowId++) {
            if (result[rowId]) {
                int dataBlock = rowId / bitsPerBlock;
                if (!accessedBlocks[dataBlock]) {
                    diskAccess(dataBlock); // Read original table block
                    accessedBlocks[dataBlock] = true;
                }
            }
        }
    
        return result;
    }
    
    
    // Perform AND operation between two bitmaps
    vector<bool> bitmapAND(const string& columnValue1, const string& columnValue2) {
        if (bitmaps.find(columnValue1) == bitmaps.end() || 
            bitmaps.find(columnValue2) == bitmaps.end()) {
            cerr << "Error: One or both bitmaps not found" << endl;
            return vector<bool>();
        }
    
        cout << "Executing AND operation: " << columnValue1 << " AND " << columnValue2 << endl;
        vector<bool> result(numRows, false);
        int physicalBlockId1 = getBitmapBlockId(columnValue1, 0);
        int physicalBlockId2 = getBitmapBlockId(columnValue2, 0);
        for (int i = 0; i < blocksPerBitmap; i++) {
            diskAccess(physicalBlockId1);
        }
        for (int i = 0; i < blocksPerBitmap; i++) {
            diskAccess(physicalBlockId2);
        }

        for (int blockIdx = 0; blockIdx < blocksPerBitmap; blockIdx++) {
            int physicalBlockId1 = getBitmapBlockId(columnValue1, blockIdx);
            int physicalBlockId2 = getBitmapBlockId(columnValue2, blockIdx);
            for (int pos = 0; pos < bitsPerBlock; pos++) {
                int rowId = blockIdx * bitsPerBlock + pos;
                if (rowId < numRows) {
                    result[rowId] = bitmaps[columnValue1][blockIdx][pos] && 
                                    bitmaps[columnValue2][blockIdx][pos];
                }
            }
        }
        // Simulate reading only data blocks where result bit is 1
        for (int rowId = 0; rowId < numRows; rowId++) {
            if (result[rowId]) {
                int dataBlock = rowId / bitsPerBlock;
                diskAccess(dataBlock);
            }
        }
    
        return result;
    }
    
    
    // Perform OR operation between two bitmaps
    vector<bool> bitmapOR(const string& columnValue1, const string& columnValue2) {
        if (bitmaps.find(columnValue1) == bitmaps.end() || 
            bitmaps.find(columnValue2) == bitmaps.end()) {
            cerr << "Error: One or both bitmaps not found" << endl;
            return vector<bool>();
        }
    
        cout << "Executing OR operation: " << columnValue1 << " OR " << columnValue2 << endl;
        vector<bool> result(numRows, false);
    
        int physicalBlockId1 = getBitmapBlockId(columnValue1, 0);
        int physicalBlockId2 = getBitmapBlockId(columnValue2, 0);
        for (int i = 0; i < blocksPerBitmap; i++) {
            diskAccess(physicalBlockId1);
        }
        for (int i = 0; i < blocksPerBitmap; i++) {
            diskAccess(physicalBlockId2);
        }

        for (int blockIdx = 0; blockIdx < blocksPerBitmap; blockIdx++) {
            int physicalBlockId1 = getBitmapBlockId(columnValue1, blockIdx);
            int physicalBlockId2 = getBitmapBlockId(columnValue2, blockIdx);
            for (int pos = 0; pos < bitsPerBlock; pos++) {
                int rowId = blockIdx * bitsPerBlock + pos;
                if (rowId < numRows) {
                    result[rowId] = bitmaps[columnValue1][blockIdx][pos] || 
                                    bitmaps[columnValue2][blockIdx][pos];
                }
            }
        }
        // Simulate reading only data blocks where result bit is 1
        for (int rowId = 0; rowId < numRows; rowId++) {
            if (result[rowId]) {
                int dataBlock = rowId / bitsPerBlock;
                diskAccess(dataBlock);
            }
        }
    
        return result;
    }
    
    
    // Get matching rows from a result bitmap
    vector<int> getMatchingRows(const vector<bool>& bitmap) {
        vector<int> rows;
        for (int i = 0; i < bitmap.size(); i++) {
            if (bitmap[i]) {
                rows.push_back(i);
            }
        }
        return rows;
    }
    
    // Print a bitmap in readable format
    void printBitmap(const vector<bool>& bitmap) {
        cout << "Bitmap: ";
        for (bool bit : bitmap) {
            cout << (bit ? "1" : "0");
        }
        cout << endl;
    }
};

// Read data.txt and return category column
vector<string> loadData(const string& filename) {
    ifstream fin(filename);
    if (!fin) {
        cerr << "Error: cannot open " << filename << "\n";
        exit(1);
    }
    vector<string> categories;
    string line;
    while (getline(fin, line)) {
        if (line.empty() || line[0] == '#') continue;
        istringstream ss(line);
        int rowId, key, value;
        string category;
        ss >> rowId >> key >> value >> category;
        categories.push_back(category);
    }
    return categories;
}

int main() {
    vector<string> categories = loadData("data.txt");
    int numRows     = categories.size();
    int bitsPerBlock = 8;   // bits per bitmap block
    int rowsPerBlock = 8;   // rows per data block

    int dataBlockCount = (numRows + rowsPerBlock - 1) / rowsPerBlock;

    cout << "=== Bitmap Index ===\n";
    cout << "Records loaded: " << numRows << "\n\n";

    // Print loaded data
    cout << "==== Data Table ====\n";
    cout << "ID  | Category\n";
    cout << "----|----------\n";
    for (int i = 0; i < numRows; i++)
        printf("%3d | %s\n", i + 1, categories[i].c_str());
    cout << "\n";

    // Find all unique category values dynamically
    set<string> uniqueVals(categories.begin(), categories.end());
    vector<string> catList(uniqueVals.begin(), uniqueVals.end());

    // --- Index Creation ---
    cout << "==== Bitmap Index Creation Phase ====\n";
    BitmapIndex bIndex(numRows, bitsPerBlock, dataBlockCount);

    seekCount = transferCount = 0;
    currentBlock = -10;

    for (const string& val : catList) {
        loadDataBlocks(numRows, rowsPerBlock);
        string label = "cat=" + val;
        for (int i = 0; i < numRows; i++)
            bIndex.setBitBuffered(label, i, categories[i] == val);
        bIndex.flushBitmapToDisk(label);
    }

    cout << "Bitmaps created for: ";
    for (const string& v : catList) cout << v << " ";
    cout << "\n";
    cout << "Index creation metrics:\n";
    cout << "  Disk seeks    : " << seekCount     << "\n";
    cout << "  Block transfers: " << transferCount << "\n";

    // --- Equality Query ---
    seekCount = transferCount = currentBlock = 0;
    string eq = "cat=" + catList[0];
    cout << "\n==== Equality Query: " << eq << " ====\n";
    vector<bool> eqResult = bIndex.equalityQuery(eq);
    bIndex.printBitmap(eqResult);
    auto eqRows = bIndex.getMatchingRows(eqResult);
    cout << "Matching rows (" << eqRows.size() << "): ";
    for (int r : eqRows) cout << r + 1 << " ";
    cout << "\nSeeks: " << seekCount << "  Transfers: " << transferCount << "\n";

    // --- AND Query (first two categories) ---
    if (catList.size() >= 2) {
        seekCount = transferCount = currentBlock = 0;
        string a = "cat=" + catList[0];
        string b = "cat=" + catList[1];
        cout << "\n==== AND Query: " << a << " AND " << b << " ====\n";
        vector<bool> andResult = bIndex.bitmapAND(a, b);
        bIndex.printBitmap(andResult);
        auto andRows = bIndex.getMatchingRows(andResult);
        cout << "Matching rows (" << andRows.size() << "): ";
        for (int r : andRows) cout << r + 1 << " ";
        cout << "\nSeeks: " << seekCount << "  Transfers: " << transferCount << "\n";
    }

    // --- OR Query (first two categories) ---
    if (catList.size() >= 2) {
        seekCount = transferCount = currentBlock = 0;
        string a = "cat=" + catList[0];
        string b = "cat=" + catList[1];
        cout << "\n==== OR Query: " << a << " OR " << b << " ====\n";
        vector<bool> orResult = bIndex.bitmapOR(a, b);
        bIndex.printBitmap(orResult);
        auto orRows = bIndex.getMatchingRows(orResult);
        cout << "Matching rows (" << orRows.size() << "): ";
        for (int r : orRows) cout << r + 1 << " ";
        cout << "\nSeeks: " << seekCount << "  Transfers: " << transferCount << "\n";
    }

    return 0;
}