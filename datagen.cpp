#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <random>
#include <set>

using namespace std;

// -------------------------------------------------------
// CONFIG — edit these before compiling/running
// -------------------------------------------------------
const int    NUM_ROWS        = 50;       // total records to generate
const int    CARDINALITY     = 10;       // number of distinct integer key values
                                         //   low  (e.g. 5)  → skewed/bitmap-friendly
                                         //   high (e.g. 50) → unique-ish keys
const bool   SKEWED          = false;    // false = uniform distribution
                                         // true  = ~70% of rows get the top-3 values
const string OUTPUT_FILE     = "data.txt";
// -------------------------------------------------------

mt19937 rng(42); // fixed seed → same data every run for reproducibility

// Generate integer keys according to cardinality + distribution
vector<int> generateKeys(int n, int cardinality, bool skewed) {
    vector<int> pool;
    for (int i = 1; i <= cardinality; i++)
        pool.push_back(i * 10);   // distinct values: 10, 20, 30 …

    vector<int> keys;
    if (!skewed) {
        // Uniform: pick randomly from the pool
        uniform_int_distribution<int> dist(0, cardinality - 1);
        for (int i = 0; i < n; i++)
            keys.push_back(pool[dist(rng)]);
    } else {
        // Skewed: top-3 values get ~70% of the rows
        for (int i = 0; i < n; i++) {
            int r = uniform_int_distribution<int>(1, 10)(rng);
            if (r <= 7 && cardinality >= 3)          // 70% → one of first 3 values
                keys.push_back(pool[uniform_int_distribution<int>(0, 2)(rng)]);
            else
                keys.push_back(pool[uniform_int_distribution<int>(0, cardinality - 1)(rng)]);
        }
    }
    return keys;
}

// For bitmap: map integer key → categorical label
string toCategory(int key) {
    // Wraps key into one of 4 labels so bitmap has meaningful low-cardinality column
    static const vector<string> labels = {"A", "B", "C", "D"};
    return labels[(key / 10 - 1) % labels.size()];
}

int main() {
    vector<int> keys = generateKeys(NUM_ROWS, CARDINALITY, SKEWED);

    // ----------------------------------------------------------
    // Write data.txt
    // Format (one record per line):
    //   <row_id>  <int_key>  <value>  <category>
    //
    // int_key  → used by Hash Index and B+ Tree
    // category → used by Bitmap Index (low-cardinality string column)
    // value    → used as the "record pointer" / payload in B+ Tree
    // ----------------------------------------------------------
    ofstream out(OUTPUT_FILE);
    if (!out) {
        cerr << "Cannot open " << OUTPUT_FILE << " for writing.\n";
        return 1;
    }

    out << "# rows=" << NUM_ROWS
        << " cardinality=" << CARDINALITY
        << " skewed=" << (SKEWED ? "yes" : "no") << "\n";
    out << "# row_id  int_key  value  category\n";

    for (int i = 0; i < NUM_ROWS; i++) {
        int rowId   = i + 1;
        int key     = keys[i];
        int value   = rowId * 100;          // arbitrary payload
        string cat  = toCategory(key);
        out << rowId << " " << key << " " << value << " " << cat << "\n";
    }
    out.close();

    // ----------------------------------------------------------
    // Terminal summary
    // ----------------------------------------------------------
    cout << "=== Data Generator ===\n";
    cout << "Rows        : " << NUM_ROWS    << "\n";
    cout << "Cardinality : " << CARDINALITY << "\n";
    cout << "Distribution: " << (SKEWED ? "Skewed (top-3 values ~70%)" : "Uniform") << "\n";
    cout << "Output file : " << OUTPUT_FILE << "\n";

    // Preview first 10 rows
    cout << "\nPreview (first 10 rows):\n";
    cout << "row_id  int_key  value  category\n";
    cout << "------  -------  -----  --------\n";
    for (int i = 0; i < min(10, NUM_ROWS); i++) {
        int    rowId = i + 1;
        int    key   = keys[i];
        int    value = rowId * 100;
        string cat   = toCategory(key);
        printf("  %3d     %4d    %5d      %s\n", rowId, key, value, cat.c_str());
    }
    if (NUM_ROWS > 10)
        cout << "  ... (" << NUM_ROWS - 10 << " more rows in " << OUTPUT_FILE << ")\n";

    // Key frequency table — confirms distribution looks right
    cout << "\nKey frequency table:\n";
    set<int> seen(keys.begin(), keys.end());
    for (int k : seen) {
        int cnt = count(keys.begin(), keys.end(), k);
        string bar(cnt, '*');
        printf("  key %4d : %3d rows  %s\n", k, cnt, bar.c_str());
    }

    // Category frequency table
    cout << "\nCategory frequency table:\n";
    set<string> seenCats;
    for (int k : keys) seenCats.insert(toCategory(k));
    for (const string& c : seenCats) {
        int cnt = count_if(keys.begin(), keys.end(),
                           [&](int k){ return toCategory(k) == c; });
        string bar(cnt, '*');
        printf("  cat  %s  : %3d rows  %s\n", c.c_str(), cnt, bar.c_str());
    }

    cout << "\ndata.txt is ready. Now run:\n";
    cout << "  ./hash    (hashIndex)\n";
    cout << "  ./btree   (btreeIndex)\n";
    cout << "  ./bitmap  (bitmapIndex)\n";

    return 0;
}