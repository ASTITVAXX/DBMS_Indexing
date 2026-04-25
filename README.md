# Comparative Analysis of Indexing Techniques

This repository is a course project for **CS315: Introduction to Database Management Systems**. The project experimentally compares three classical indexing techniques — Hash Index, B+ Tree, and Bitmap Index — under different query types and data characteristics. Each index is implemented in C++ and simulated to measure disk seek and transfer metrics, giving concrete insight into when each technique is most effective.

The three indexing techniques covered are:
1. **Hash Indexing** (`hashIndex.cpp`)
2. **B+ Tree Indexing** (`btreeIndex.cpp`)
3. **Bitmap Indexing** (`bitmapIndex.cpp`)

A data generator tool (`dataGenerator.cpp`) is provided to produce datasets of configurable size, cardinality, and distribution, which all three index files read automatically.

---

# File Descriptions

## `hashIndex.cpp`

Implements a **static hash index** using modulo-based hashing. Keys are mapped to a fixed number of buckets. When a bucket is full, overflow is handled by chaining linked overflow blocks. The number of buckets scales automatically with the dataset size (approximately `n / 3` buckets for `n` records), and each block holds up to 3 keys.

**Disk simulation:** Every bucket or overflow block read/written counts as one transfer. A seek is recorded whenever the access is non-sequential (i.e., not the immediately next block).

### Queries

**Equality query** — `search(key)`

The only query type supported by a hash index. The key is hashed to find its bucket, and the bucket (and any overflow chain) is scanned for a match.

- Hash function: `hash(key) = ((key % numBuckets) + numBuckets) % numBuckets`
- Best case: key found in the primary bucket — 1 block checked.
- Worst case: key is in a long overflow chain — multiple blocks checked.
- A hash index cannot answer range queries efficiently; it must do a full scan for those.

---

## `btreeIndex.cpp`

Implements a **B+ Tree index**. Keys are stored in sorted order across leaf nodes, which are linked together as a doubly-traversable list. Internal nodes act as routing guides. The tree order is calculated from configurable block parameters (block size `C`, key size `γ`, pointer size `η`):

```
order = (C - η) / (2 × (γ + η))
```

With the default parameters (`C=512`, `γ=4`, `η=8`), order = 21, meaning each node holds up to 42 keys.

**Disk simulation:** Every node access (read during traversal, or write during split) counts as one disk transfer. A seek is recorded on non-sequential access.

### Queries

**Equality query** — `search(key)`

Traverses from the root down to the appropriate leaf node by following routing keys at each internal node, then scans the leaf for the exact key.

- Cost: `O(log n)` — proportional to tree height.
- Returns the first matching value found (by insertion order among duplicates).

**Range query: less than** — `searchLessThan(threshold)`

Goes to the leftmost leaf and scans right through the linked leaf list, collecting all key-value pairs where `key < threshold`. Stops as soon as a key ≥ threshold is encountered.

- Cost: one seek to reach the leftmost leaf, then sequential transfers across matching leaf blocks.

**Range query: greater than** — `searchGreaterThan(threshold)`

Traverses the tree to find the leaf where `threshold` would be, then scans right through the remaining leaves collecting all pairs where `key > threshold`.

- Cost: `O(log n)` to reach the start leaf, then sequential transfers for the rest.

The query threshold is automatically set to the **median key** of the loaded dataset so that both range queries retrieve roughly half the records each, giving meaningful metrics.

---

## `bitmapIndex.cpp`

Implements a **bitmap index** over a low-cardinality categorical column. For each distinct category value (e.g. A, B, C, D), a bitmap is created with one bit per row — bit is `1` if that row belongs to the category, `0` otherwise. Bitmaps are stored in blocks on a separate partition from the data.

**Disk simulation:** Loading the data table, writing bitmap blocks to disk, and reading bitmap blocks during queries are all tracked as seeks and transfers.

### Queries

**Equality query** — `equalityQuery("cat=X")`

Reads the bitmap for category X block by block, then fetches only the data blocks where the result bit is `1`.

- Cost: `blocksPerBitmap` transfers to read the bitmap + one transfer per matching data block.
- Best suited for low-cardinality columns — the bitmap for a column with 4 distinct values is compact and cheap to read.

**AND query** — `bitmapAND("cat=X", "cat=Y")`

Reads both bitmaps fully into memory, performs a bitwise AND, then fetches data blocks for rows where the result is `1`. Since a single row can only belong to one category, the AND of two distinct-category bitmaps always yields an empty result (no row is simultaneously in category A and category B).

- Cost: 2 × `blocksPerBitmap` transfers + data block fetches for matching rows.
- Useful for multi-column scenarios (e.g. `Gender=F AND Result=Pass`).

**OR query** — `bitmapOR("cat=X", "cat=Y")`

Reads both bitmaps, performs a bitwise OR, then fetches data blocks for all rows where either bit is `1`.

- Cost: 2 × `blocksPerBitmap` transfers + data block fetches for matching rows.
- The OR of two categories covers all rows belonging to either.

Category labels (A, B, C, D) are detected dynamically from the loaded data — no hardcoding required.

---

## `dataGenerator.cpp`

A standalone data generation tool that produces `data.txt`, the common input file read by all three index programs. This eliminates the need to manually edit any index file when changing the dataset.

### Configuration

Three constants at the top of the file control the output:

```cpp
const int    NUM_ROWS    = 50;    // total number of records to generate
const int    CARDINALITY = 10;    // number of distinct integer key values
const bool   SKEWED      = false; // false = uniform, true = skewed distribution
```

| Parameter | Effect |
|---|---|
| `NUM_ROWS` | Dataset size. Try 50, 500, 5000 to observe scaling behaviour. |
| `CARDINALITY` | Number of distinct integer keys. Low (e.g. 4) favours bitmap; high (e.g. 50) favours hash/btree. |
| `SKEWED` | When `true`, ~70% of rows are assigned one of the top 3 key values, simulating real-world skew. |

### Output format

`data.txt` has one record per line with four columns:

```
# row_id  int_key  value  category
1         40       100    D
2         80       200    D
...
```

| Column | Used by |
|---|---|
| `int_key` | Hash Index (hash key) and B+ Tree (search/range key) |
| `value` | B+ Tree (payload stored at leaf nodes) |
| `category` | Bitmap Index (low-cardinality string column: A, B, C, or D) |

The category is derived from `int_key` by mapping it to one of four labels (A/B/C/D), so cardinality of the integer column directly controls the number of distinct categories in the bitmap column.

### Terminal output

Running the generator prints a summary including a preview of the first 10 rows, a key frequency table with a bar chart to visually confirm the distribution, and a category frequency table relevant to the bitmap index.

---

# How to Compile

All four files compile independently with `g++`. No external libraries are required.

```bash
g++ dataGenerator.cpp  -o gen
g++ hashIndex.cpp      -o hash
g++ btreeIndex.cpp     -o btree
g++ bitmapIndex.cpp    -o bitmap
```

---

# How to Run and Test

### Step 1 — Generate data

Edit the three config constants at the top of `dataGenerator.cpp`, then compile and run:

```bash
g++ dataGenerator.cpp -o gen && ./gen
```

This creates `data.txt` in the current directory. The terminal will print a preview and frequency tables to confirm the data looks as expected.

### Step 2 — Run the index programs

All three programs read `data.txt` automatically from the current directory:

```bash
./hash
./btree
./bitmap
```

Each program prints its index structure, query results, and disk metrics (seeks and transfers) for every query type it supports.

### Suggested experiments

Change the config in `dataGenerator.cpp`, rerun `./gen`, then rerun the indexes to observe how metrics change:

| Experiment | `NUM_ROWS` | `CARDINALITY` | `SKEWED` | What to observe |
|---|---|---|---|---|
| Baseline | 50 | 10 | false | Normal behaviour across all three |
| Low cardinality | 50 | 4 | false | Bitmap has fewer, more compact bitmaps; hash gets heavy overflow |
| High cardinality | 50 | 50 | false | Hash/btree handle well; bitmap has many sparse bitmaps |
| Skewed distribution | 50 | 10 | true | Hash overflow chains grow on hot keys; btree unaffected |
| Large dataset | 500 | 10 | false | Btree height grows; hash overflow increases; bitmap scales linearly |
| Large + skewed | 500 | 10 | true | Worst case for hash overflow chains |

---

# Assumptions

## Hash Indexing
1. Static hashing — the number of buckets is fixed at creation time and does not resize.
2. Overflow is handled by chaining linked overflow blocks (not open addressing).
3. The hash function uses modulo: `hash(key) = ((key % numBuckets) + numBuckets) % numBuckets`. The double-modulo form ensures negative keys are handled correctly.

## B+ Tree Indexing
1. Duplicate keys are supported — duplicate entries are inserted in order of arrival (later duplicates appear after earlier ones in the leaf).
2. All entries of a leaf node are assumed to be stored in the same data block.
3. Tree order is computed from block parameters rather than hardcoded, so changing `C`, `γ`, or `η` in `main()` adjusts the tree structure automatically.

## Bitmap Indexing
1. Database records are stored sequentially, so building a bitmap requires only one seek to the first record block, followed by sequential reads.
2. RAM is assumed large enough to hold a full bitmap column in memory before it is flushed to disk in one pass.
3. Bitmap blocks and data blocks are stored on separate partitions with independent block sizes (`bitsPerBlock` for bitmaps, `rowsPerBlock` for data).