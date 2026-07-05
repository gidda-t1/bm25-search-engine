#include <iostream>
#include <algorithm>
#include <bzlib.h>
#include <expat.h>
#include <string>
#include <cstring>
#include <unordered_set>
#include <unordered_map>
#include <map>
#include <fstream>
#include <vector>  // to hold list of words
#include <cctype> // for isalnum and tolower


//Memory for knowing where are we exactly.
struct WikiState
{
    bool in_page = false;
    bool in_title = false;
    bool in_text = false;

    int pages_processed = 0;
    std::string current_title; // temporarily storing the title
    std:: string current_text; // temporarily storing the text

    //SPIMI variables
    std::map<std::string, std::vector<std::pair<int,int>>> inverted_index;  // word --> (docID, Wordfreq)
    int current_block_id = 0;

    //storing file
    std::ofstream* doc_map_file; // pointer to write in the file continously.

};

//  ===================================================
//  PHASE 1 : DATA STREAMING AND CLEANING
//  ===================================================


//================> Text Normalization
std::vector<std::string> tokenizer(const std::string& raw_text)
{
    std::vector<std::string> processed_words;
    std::string current_word;
    int frequency;
    processed_words.reserve(raw_text.size()/5); // in Englis -> words are 5 letters long on an average.
// If number of words are greater than reserved thing, then vector does its usual stuff --> create, copy, delete.
    current_word.reserve(32); //90% of the english words are below 32letters    

    //stop words
    static const  std::unordered_set<std::string> STOP_WORDS = {
    "a", "about", "above", "after", "again", "against", "all", "am", "an", "and", 
    "any", "are", "aren't", "as", "at", "be", "because", "been", "before", "being", 
    "below", "between", "both", "but", "by", "can't", "cannot", "could", "couldn't", 
    "did", "didn't", "do", "does", "doesn't", "doing", "don't", "down", "during", 
    "each", "few", "for", "from", "further", "had", "hadn't", "has", "hasn't", 
    "have", "haven't", "having", "he", "he'd", "he'll", "he's", "her", "here", 
    "here's", "hers", "herself", "him", "himself", "his", "how", "how's", "i", 
    "i'd", "i'll", "i'm", "i've", "if", "in", "into", "is", "isn't", "it", "it's", 
    "its", "itself", "let's", "me", "more", "most", "mustn't", "my", "myself", 
    "no", "nor", "not", "of", "off", "on", "once", "only", "or", "other", "ought", 
    "our", "ours", "ourselves", "out", "over", "own", "same", "shan't", "she", 
    "she'd", "she'll", "she's", "should", "shouldn't", "so", "some", "such", 
    "than", "that", "that's", "the", "their", "theirs", "them", "themselves", 
    "then", "there", "there's", "these", "they", "they'd", "they'll", "they're", 
    "they've", "this", "those", "through", "to", "too", "under", "until", "up", 
    "very", "was", "wasn't", "we", "we'd", "we'll", "we're", "we've", "were", 
    "weren't", "what", "what's", "when", "when's", "where", "where's", "which", 
    "while", "who", "who's", "whom", "why", "why's", "with", "won't", "would", 
    "wouldn't", "you", "you'd", "you'll", "you're", "you've", "your", "yours", 
    "yourself", "yourselves"
};




    for(char c: raw_text)
    {
        if(std::isalnum(static_cast<unsigned char>(c))) current_word+=tolower(static_cast<unsigned char>(c));
        else if(!current_word.empty()) 
        {
            if(STOP_WORDS.find(current_word)==STOP_WORDS.end()) processed_words.push_back(current_word);
            current_word.clear();
        }
    }
    
    if(!current_word.empty() && STOP_WORDS.find(current_word)==STOP_WORDS.end() ) processed_words.push_back(current_word);
    return processed_words;
} 


//flush mechanism (RAM -> DISK)
void flush_block(WikiState* state)
{
    std:: string filename = "index_blocks/index_block_" + std::to_string(state->current_block_id)+".txt";
    std:: ofstream index_file(filename);
    

    // output format : word docId, freq
    for(auto& it : state->inverted_index)
    {
        index_file << it.first;
        for(int i=0;i<it.second.size();i++) index_file <<" "<< it.second[i].first<<","<<it.second[i].second;
        index_file << "\n";
    }

    state->inverted_index.clear();
    state->current_block_id++;
}



//================> Parsing setup
//Trigger 1
void XMLCALL startElement(void* userData, const XML_Char* name, const XML_Char** atts) {
    // Grab our memory structure
    WikiState* state = static_cast<WikiState*>(userData); // user data was generic pointer, cpp wont let us use the value until we say what exaxctly it is. 
    std::string tag(name); // Telling string tag not to be empty, copy the contents of the name.Basically a constructor.


    if (tag == "page") state->in_page = true; 
    else if (state->in_page && tag == "title") state->in_title = true; // Turn the title switch ON
    else if (state->in_page && tag == "text")  state->in_text = true;  // Turn the text switch ON
}

//Trigger 2
void XMLCALL characterData(void* userData, const XML_Char* s, int len) // len is the number of bytes in the specific chunk of text Expat just extracted.
{
    WikiState* state = static_cast<WikiState*>(userData);

    if(state->in_title)  state->current_title.append(s, len);
    if(state->in_text)  state->current_text.append(s, len);
}

//Trigger 3
void XMLCALL endElement(void* userData, const XML_Char* name)
{
    WikiState* state = static_cast<WikiState*>(userData);
    std:: string tag(name);
    

    //Turning the switch OFF   
    if(tag=="page") 
    {
        
        std::vector<std::string> clean_words = tokenizer(state->current_text); 
        int doc_len = clean_words.size();
        
        //writing in the doc_map
        std::replace(state->current_title.begin(), state->current_title.end(), '\n', ' '); // removes accidental errors.
        *(state->doc_map_file) << state->pages_processed <<" "<<doc_len <<" "<<state->current_title<<"\n";

        

        //creating a local freqMap
        std::unordered_map<std::string, int> term_freq;
        for(std::string& word : clean_words) term_freq[word]++;

        //storing the docID and termFreq in inverted index map
        for(auto& pair : term_freq) state->inverted_index[pair.first].push_back({state->pages_processed, pair.second});
        

        //PRINTING A MESSAGE
         if (state->pages_processed % 1000 == 0) std::cout << "Processed " << state->pages_processed << " articles...\n";
        

        //Flushing the block into hard drive after 50,000 articles.
        if((state->pages_processed+1) % 50000   == 0 ) flush_block(state);
        
        
    
        state->current_text.clear();
        state->current_title.clear();
        state->in_page = false;
        state->pages_processed++;
    }
    else if(tag=="title") state->in_title = false; 
    else if(tag=="text") state->in_text = false;
    
    
}




//===================MAIN FUNCTION=======================
int main()
{
    //unzipping the compressed file
    FILE* f = fopen("22gbdata.bz2","rb");
    int bzerror;
    BZFILE* bzf = BZ2_bzReadOpen(&bzerror, f, 0, 0, NULL, 0); // attaches the decompression machine to the file.

    //setup the expat xml parser
    XML_Parser parser = XML_ParserCreate(NULL); // setting to english UTF-8 encoding 
    WikiState state;
    XML_SetUserData(parser, &state);

    //Telling expat -- which trigger to be used
    XML_SetElementHandler(parser, startElement, endElement); // When found tags
    XML_SetCharacterDataHandler(parser, characterData); // When found rawText 


    //Opening the docMap .txt
    std:: ofstream doc_map_out("doc_map.txt");
    state.doc_map_file = &doc_map_out;

    // setting the buffer ( the pipe)
    const int BUFFER_SIZE = 65536; // 64 kiloBytes
    char buffer[BUFFER_SIZE];

    //The pump
    while(true)
    {
        int bytes_read = BZ2_bzRead(&bzerror, bzf, buffer, BUFFER_SIZE ); //unzipping happens here, and buffer is overwritten without reseting the buffer array
        if (bzerror == BZ_OK || bzerror == BZ_STREAM_END) {
            
            // Push that 64KB buffer into Expat. 
            // Expat will automatically fire the triggers we wrote above!
            XML_Parse(parser, buffer, bytes_read, bzerror == BZ_STREAM_END); 
            
            // If the file is completely empty, break the loop.
            if (bzerror == BZ_STREAM_END) break; 
        }
        
    }
    
    //closig the docMap .txt
    
    
    //leftover words in the dictionary.
    if(!state.inverted_index.empty())
    {
        flush_block(&state);
    }
    
    
    //Clean Up
    XML_ParserFree(parser);
    BZ2_bzReadClose(&bzerror, bzf); //Turns off decompresion machine
    state.doc_map_file->close();
    fclose(f); //Locks the 22gb file


    return 0;
}





// commands to run
//g++ -O3 -std=c++17 main.cpp -o main -lexpat -lbz2
// ./main