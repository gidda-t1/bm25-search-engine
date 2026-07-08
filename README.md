# Wikipedia BM25 Search Engine 🚀

A high-performance, command-line search engine built from scratch in C++ to index and query a massive 22GB compressed Wikipedia XML dataset. 

This project implements a complete Information Retrieval (IR) pipeline, utilizing the **Single-Pass In-Memory Inversion (SPIMI)** algorithm for memory-efficient indexing, a **K-way Min-Heap Merge** for index consolidation, and the industry-standard **Okapi BM25** algorithm for highly accurate document ranking. 

By leveraging byte-offset lexicons and direct disk seeks, the engine is capable of executing multi-word queries across millions of documents in **under 50 milliseconds**.

## ✨ Key Features
* **Streaming Decompression & Parsing:** Streams data directly from `.bz2` archives using `bzip2` and parses the XML structure on-the-fly using `Expat`, preventing RAM exhaustion.
* **Intelligent Text Normalization:** Custom tokenizer with alphanumeric filtering, lowercase conversion, and O(1) stop-word removal.
* **SPIMI Indexing:** Dynamically builds inverted indexes in RAM and flushes them to disk in chunks to maintain a strict memory footprint.
* **K-Way External Merge Sort:** Uses a custom priority queue (min-heap) to efficiently merge thousands of temporary index blocks into a single master index.
* **O(1) Disk Seeks:** Generates a byte-offset Lexicon, allowing the search phase to instantly jump to the exact location of a word's postings list on the hard drive.
* **Logarithmic BM25 Scoring:** Ranks search results using TF-IDF principles, adjusting for document length and term saturation.

## 🏗️ System Architecture

The engine is divided into three distinct execution phases:

1. **Phase 1: Data Ingestion (`main.cpp`)**
   - Unzips the `22gbdata.bz2` Wikipedia dump in 64KB chunks.
   - Event-driven XML parsing isolates `<title>` and `<text>` tags.
   - Tokenizes text, removes stop words, and maps Term Frequencies (TF).
   - Flushes inverted index blocks (`index_block_X.txt`) to disk every 50,000 articles.
   - Generates `doc_map.txt` containing metadata (DocID, Length, Title).

2. **Phase 2: Index Consolidation (`merge.cpp`)**
   - Detects all generated index blocks.
   - Initializes a Min-Heap with the first word of each block.
   - Merges identical words and writes the consolidated postings list to `master_index.txt`.
   - Records the exact byte-offset of every unique word into `lexicon.txt`.

3. **Phase 3: Search & Retrieval (`search.cpp`)**
   - **Boot Phase:** Loads `lexicon.txt` and `doc_map.txt` into RAM.
   - **Query Phase:** Tokenizes user input, looks up byte-offsets in the Lexicon, and instantly reads postings from the Master Index.
   - **Scoring Phase:** Calculates BM25 scores for matching documents and returns the top 15 results.

## 🛠️ Prerequisites

To compile and run this project, you need a C++17 compatible compiler and the following libraries:
* `g++` 
* `libexpat1-dev` (XML Parser)
* `libbz2-dev` (Bzip2 Decompression)

**Ubuntu/Debian Installation:**
sudo apt-get update
sudo apt-get install g++ libexpat1-dev libbz2-dev

## 🚀 Build & Run Instructions

Ensure your Wikipedia dataset (named `22gbdata.bz2`) is in the root directory, and create a folder named `index_blocks` before starting.

mkdir index_blocks

### 1. Run the Indexer
Compile and execute `main.cpp` to parse the dataset and generate index blocks.

g++ -O3 -std=c++17 main.cpp -o main -lexpat -lbz2
./main

### 2. Merge the Indexes
*(Note: You may need to increase your open file limit if you generated a large number of blocks).*

ulimit -n 8192
g++ -O3 -std=c++17 merge.cpp -o merge
./merge

### 3. Launch the Search Engine
Compile and boot up the interactive query interface.

g++ -O3 -std=c++17 search.cpp -o search
./search

Once booted, you can enter queries directly into the terminal! Type `exit` or `quit` to close the engine.

## 📊 Performance 
* **Optimized C++ (`-O3`)**: Extensively utilizes the C++ Standard Template Library (STL).
* **Low Latency**: Post-boot search times consistently clock in at `<50ms` by avoiding full file scans and leveraging CPU L1/L2 caching.
* **Scalable**: The architecture is designed to handle datasets significantly larger than system RAM.

---
*Created as a comprehensive exploration of Systems Engineering, Data Structures, and Information Retrieval.*
