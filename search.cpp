#include <iostream>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <sstream>
#include <cctype>
#include <algorithm>
#include <cmath> 
#include <chrono> 

//Industry standard constants for scoring using BM25 algorithm of ranking
const double k1 = 1.2;
const double b = 0.75;

struct DocMetadata {
    int length; 
    std::string title;
};

struct Posting {
    int doc_id;
    int term_freq;
};

std::vector<std::string> tokenize_query(const std::string& raw_text) {
    std::vector<std::string> tokens;
    std::string current_word;
    for (char c : raw_text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            current_word += std::tolower(static_cast<unsigned char>(c));
        } else if (!current_word.empty()) {
            tokens.push_back(current_word);
            current_word.clear();
        }
    }
    if (!current_word.empty()) tokens.push_back(current_word);
    return tokens;
}

int main() {
   

    std::cout << "\n========================================\n";
    std::cout << "   BOOTING WIKIPEDIA ENGINE (BM25)      \n";
    std::cout << "========================================\n";

    auto boot_start = std::chrono::high_resolution_clock::now();

    // 1. LOAD THE LEXICON
    std::cout<<"LOADING LEXICON FILE INTO RAM\n";
    std::unordered_map<std::string, long long> lexicon;
    std::ifstream lexicon_file("lexicon.txt");
    std::string word;
    long long offset;
    while (lexicon_file >> word >> offset) lexicon[word] = offset;
    lexicon_file.close();

    // 2. LOAD DOCUMENT MAP
    std::cout<<"LOADING DOCUMENT MAP FILE INTO RAM\n";
    std::vector<DocMetadata> doc_map;
    doc_map.reserve(24000000); // because i have 24 million articles * 36 bytes for docMetadata struct --> converts to 900 MB
    std::ifstream doc_map_file("doc_map.txt");
    int doc_id, doc_length;
    std::string title, line;
    double total_corpus_length = 0;
    int total_documents = 0;
    
    while (std::getline(doc_map_file, line)) {
        std::stringstream ss(line);
        if (ss >> doc_id >> doc_length) {
            std::getline(ss, title); 
            if (!title.empty() && title[0] == ' ') title.erase(0, 1); 
            if (doc_id >= doc_map.size()) doc_map.resize(doc_id + 1);
            doc_map[doc_id] = {doc_length, title};
            total_corpus_length += doc_length;
            total_documents++;
        }
    }
    doc_map_file.close();
    double avg_doc_len = (total_documents > 0) ? (total_corpus_length / total_documents) : 1.0;

    // 3. CONNECT TO MASTER INDEX
    std::ifstream master_file("master_index.txt");

    auto boot_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> boot_duration = boot_end - boot_start;
    std::cout << "\n> ENGINE READY in " << boot_duration.count() << " seconds.\n\n";

    // 4. THE INTERACTIVE SEARCH LOOP
    std::string raw_input;
    while (true) {
        std::cout << "Search > ";
        std::getline(std::cin, raw_input);
        if (raw_input == "exit" || raw_input == "quit") break;
        
        std::vector<std::string> query_words = tokenize_query(raw_input);
        if (query_words.empty()) continue;

        auto query_start = std::chrono::high_resolution_clock::now();

        std::vector<std::vector<Posting>> all_word_postings;
        bool missing_word = false;


        //
        for (const std::string& query_word : query_words) {
            auto it = lexicon.find(query_word);
            if (it == lexicon.end()) {
                missing_word = true; 
                break; 
            }

            master_file.seekg(it->second); 
            std::string index_line;
            std::getline(master_file, index_line);
            
            std::stringstream ss(index_line);
            std::string verify_word, posting_token;
            ss >> verify_word; 

            std::vector<Posting> current_postings;

        
            while(ss>>posting_token)
            {
                size_t commaPos = posting_token.find(',');
                if(commaPos != std::string::npos)
                {
                    int id = stoi(posting_token.substr(0, commaPos));
                    int tf = stoi(posting_token.substr(commaPos+1));
                    current_postings.push_back({id, tf});
                }
            }
            all_word_postings.push_back(current_postings);
        }

        if (missing_word) {
            std::cout << "\nNo exact multi-word matches found.\n\n";
            continue;
        }

        std::unordered_map<int, double> doc_scores;
        std::unordered_map<int, int> doc_match_count;
        int num_query_words = query_words.size();

       
        //finding the score for a particular document for a given word and storing in doc_score
        for(const auto& posting : all_word_postings)
        {
            int nt = posting.size();
            double idf = std::log((total_documents-nt+0.5)/(nt+0.5) + 1.0);

            for(const auto& p: posting)
            {
                doc_match_count[p.doc_id]++;
                int  f = p.term_freq;
                int  doc_len = doc_map[p.doc_id].length;
                double tf_score = (f * (k1 + 1.0)) / (f + k1 * (1-b+b*(doc_len/avg_doc_len)));

                doc_scores[p.doc_id] += tf_score* idf;
            }
        }

        //
        std::vector<std::pair<double, int>> ranked_results; // {Score, DocID}

        for(const auto& p : doc_match_count)
        {
            if(p.second == num_query_words) 
            {
                ranked_results.push_back({doc_scores[p.first], p.first});
            }
        }

        //sorting in descending order in the ranked results
        std::sort(ranked_results.begin(), ranked_results.end(), 
            [](const std::pair<double, int>& a, const std::pair<double, int>& b) {
                return a.first > b.first; 
            });


        // stoping query profiling
        auto query_end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> query_ms = query_end - query_start;

        // Print Output
        std::cout << "\n--- Top BM25 Results for '" << raw_input << "' ---\n";
        if (ranked_results.empty()) {
            std::cout << "No exact matches found.\n";
        } else {
            const int MAX_RESULTS = 15; 
            int display_count = 0;
            
            for (const auto& result : ranked_results) {
                double score = result.first;
                int doc_id = result.second;
                
                if (doc_id < doc_map.size() && !doc_map[doc_id].title.empty()) {
                    std::cout << (display_count + 1) << ". " << doc_map[doc_id].title 
                              << " [BM25: " << score << "]\n";
                    display_count++;
                }
                if (display_count >= MAX_RESULTS) break;
            }
            std::cout << "------------------------------------\n";
            std::cout << "Ranked " << ranked_results.size() << " exact matches in " << query_ms.count() << " ms!\n\n";
        }
    }

    master_file.close();
    return 0;
}


// g++ -O3 -std=c++17 search.cpp -o search
// ./search

// ### What to Expect:
// 1. **Boot Time:** When you run `./search`, it will take maybe 1-4 seconds to suck the `lexicon.txt` and `doc_map.txt` into RAM. The profiler will print exactly how fast it achieved this.
// 2. **Search Time:** When you type a query like `"machine learning"`, it will instantaneously seek to those two words in the Master Index, extract the frequencies, run the logarithmic BM25 math across thousands of matching articles, sort them, and print the top 15 results. Because you built this in C++ with L1 CPU caching in mind, this entire process should take **under 50 milliseconds**.

// You have successfully built an industry-standard, OS-optimized, DSA-driven Search Engine from scratch. Compile this up and run a few test searches!