#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <queue>
#include <sstream>
#include <filesystem> 


struct HeapNode 
{
    std::string word;
    std::string docIDs_and_freqs; // Holds the raw string payload (e.g., " 150,5 200,1")
    int block_id;
};

//Custom comparator for 2 nodes
struct CompareNode
{
    bool operator()(const HeapNode& a, const HeapNode& b) const
    {
        if(a.word == b.word) return a.block_id > b.block_id;
        return a.word > b.word;
    }
};


int main()
{
    // Optimize standard I/O operations for maximum speed
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(NULL);

    std:: string block_directory = "index_blocks";
    int number_blocks = 0;

    //detecting the number of index_blocks
    auto start_pointer = std::filesystem::directory_iterator(block_directory);
    auto end_pointer = std::filesystem::directory_iterator(); // A special "empty" pointer

    for(auto it = start_pointer; it != end_pointer; ++it) 
    {
        auto const& entry = *it;
        if (entry.is_regular_file()) number_blocks++;
    }
    std::cout<<"Detected "<<number_blocks<<" .txt files\nMerging all the files\n";

    //opening all the files dynamically
    std::vector<std::ifstream> files(number_blocks);
    std::priority_queue<HeapNode, std:: vector<HeapNode>, CompareNode> minHeap;

    for(int i=0;i<number_blocks;i++)
    {
        std::string filename = block_directory + "/index_block_" + std::to_string(i) + ".txt";
        files[i].open(filename);

        //Reads the first line of the .txt index files.
        std:: string line;
        if(std:: getline(files[i], line))
        {
            std:: stringstream ss(line); // (stringstream) string stored in RAM, easily chopped when seen a whitespace.
            HeapNode node;
            node.block_id = i; 
            ss>>node.word; // word stored in the node.word
            std::getline(ss, node.docIDs_and_freqs);  // docID storrd in node

            minHeap.push(node); // pushing the node in to minHeap
        }
    }

    //Opening the final output files
    std::ofstream master_file("master_index.txt");
    std::ofstream lexicon_file("lexicon.txt");


    bool firstWord = true;
    std:: string prev_word = "";
    
    //Pushing the data in the lexicon and master_index .txt files
    while(!minHeap.empty())
    {
        HeapNode top_node = minHeap.top();
        minHeap.pop();

        //if the word is the duplicate
        if(prev_word == top_node.word)  master_file << top_node.docIDs_and_freqs;
        
        //if not first word, then we first need a newline 
        else
        {
            if(!firstWord) master_file << "\n";
            firstWord = false;

            //update the lexicon file to get the exact offset later on
            std::ios::pos_type byte_offset = master_file.tellp(); // pos_type --> special int to hold large integers. (.tellp()) give us an integer saying how long did master file moved from the beginning
            lexicon_file << top_node.word << " " << byte_offset<<"\n";
            
            //writing the word into the masterFile
            master_file<< top_node.word <<top_node.docIDs_and_freqs;
            prev_word = top_node.word;
        }


        //Moving the line in the selected .txt by one line
        std:: string nextLine;
        if(std::getline(files[top_node.block_id], nextLine))
        {
            std::stringstream ss(nextLine);
            HeapNode node;
            ss >> node.word;
            std::getline(ss, node.docIDs_and_freqs);
            node.block_id = top_node.block_id;

            minHeap.push(node);
        }
    }

    for(int i=0;i<number_blocks;i++) files[i].close();
    master_file.close();
    lexicon_file.close();

    std::cout<<"\nSUCCESSFULLY MERGED ALL THE INDEX_BLOCKS INTO MASTER_INDEX";


}



//to run the commands - ulimit -n 8192
//g++ -O3 -std=c++17 merge.cpp -o merge
//./merge