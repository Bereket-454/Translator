#include "hashtable.h" // Include header file defining the hashtable and translation classes
#include <fstream>     // For file input/output operations
#include <sstream>     // For string stream operations (used in parsing)
#include <algorithm>   // For std::find and std::transform
#include <cctype>      // For std::tolower
#include <stdexcept>   // For std::runtime_error and other standard exceptions
#include <iostream>    // For standard input/output

// --- Helpers for dynamic resizing (local to this .cpp) ---
static bool isPrime(int n) { // Checks if a number is prime
    if (n <= 1) return false; // 0 and 1 are not prime
    for (int i = 2; i * i <= n; ++i) { // Only check up to sqrt(n)
        if (n % i == 0) return false; // If divisible, not prime
    }
    return true; // Prime if no divisors found
}

static int findNextPrime(int n) { // Finds the next prime number >= n
    while (!isPrime(n)) { // Keep incrementing until a prime is found
        ++n;
    }
    return n; // Return the found prime
}

// Helper to trim leading/trailing whitespace
static std::string trim(const std::string &s) { // Removes leading and trailing whitespaces
    auto first = s.find_first_not_of(" \t\n\r"); // Find first non-whitespace character
    if (first == std::string::npos) return ""; // If string is all whitespace
    auto last  = s.find_last_not_of(" \t\n\r"); // Find last non-whitespace character
    return s.substr(first, last - first + 1); // Return trimmed substring
}

// Helper function to convert a string to lowercase
std::string toLower(const std::string& str) { // Converts all characters in string to lowercase
    std::string lower = str; // Make a copy of the input string
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return std::tolower(c); }); // Apply tolower to each char
    return lower; // Return the lowercase string
}

// -------------------------
// Translation implementation
// -------------------------

Translation::Translation(std::string meaningsStr, std::string lang) // Constructor for Translation class
  : language(std::move(lang)) // Initialize language using move semantics
{
    std::istringstream ss(meaningsStr); // Create a stream from meaningsStr
    std::string m;
    while (std::getline(ss, m, ';')) { // Split meaningsStr by semicolon
        m = trim(m); // Trim each meaning
        if (!m.empty()) // If not empty after trimming
            meanings.push_back(std::move(m)); // Add meaning to vector
    }
}

void Translation::addMeaning(string newMeanings) { // Adds new meanings to the translation
    std::istringstream ss(newMeanings); // Create a stream from input string
    std::string m;
    while (std::getline(ss, m, ';')) { // Split newMeanings by semicolon
        m = trim(m); // Trim whitespace
        if (m.empty()) continue; // Skip empty strings
        // only add if not already present
        if (std::find(meanings.begin(), meanings.end(), m) == meanings.end()) { // Check if m is not already in meanings
            meanings.push_back(std::move(m)); // Add the new unique meaning
        }
    }
}



//=======================================================================

// -----------------------
// Entry implementation
// -----------------------

Entry::Entry(std::string wordStr, std::string meaningsStr, std::string lang)  // Constructor initializing an Entry with a word, initial meanings, and language
  : word(std::move(wordStr)), deleted(false)                                  // Initialize word by moving, set deleted flag to false
{
    // Use Translation’s constructor logic to seed the first translation
    translations.emplace_back(meaningsStr, lang);                             // Create and add a Translation from meaningsStr and lang
}

void Entry::addTranslation(std::string newMeanings, std::string lang) {      // Add meanings under a given language to this Entry
    // 1) If there’s already a Translation for this language, append to it
    for (auto &t : translations) {                                            // Iterate over existing translations
        if (t.language == lang) {                                             // Check if language matches
            t.addMeaning(newMeanings);                                        // Append new meanings to existing Translation
            return;                                                           // Done, exit function
        }
    }
    // 2) Otherwise, create a new Translation entry
    translations.emplace_back(newMeanings, lang);                             // No existing Translation: create and add a new one
}

void Entry::print() {                                                         // Print all translations for this Entry
    // Print each language and its semicolon-separated meanings
    for (auto &t : translations) {                                            // Iterate over each Translation
        std::cout << t.language << " : ";                                     // Print language label
        for (size_t i = 0; i < t.meanings.size(); ++i) {                      // Iterate through meanings vector
            std::cout << t.meanings[i];                                       // Print each meaning
            if (i + 1 < t.meanings.size())                                   // If not the last meaning
                std::cout << "; ";                                            // Print separator
        }
        std::cout << "\n";                                                     // Newline after each language block
    }
}



//=======================================================================

HashTable::HashTable(int initialCapacity) {                            // Constructor initializing the hash table with given capacity
    // Find a prime ≥ initialCapacity for better distribution
    this->capacity = findNextPrime(initialCapacity);                    // Set capacity to the next prime ≥ initialCapacity
    buckets = new Entry*[capacity];                                    // Allocate array of pointers to Entry
    for (int i = 0; i < capacity; ++i) {                                // Initialize each bucket to nullptr
        buckets[i] = nullptr;                                           // No entries in any bucket initially
    }
    size = 0;                                                           // No entries stored initially
    collisions = 0;                                                     // No collisions have occurred yet
}

unsigned int HashTable::getSize() {                                    // Returns the number of entries in the table
    return size;                                                       // Simply return current size
}

unsigned int HashTable::getCollisions() {                              // Returns the total collisions encountered
    return collisions;                                                 // Simply return collision count
}

// Polynomial Rolling Hash (Original)
unsigned long HashTable::hashCode(string word) {                       // Computes hash code for a given word
    unsigned long hash = 0;                                            // Initialize hash accumulator
    const unsigned long multiplier = 37;                               // Multiplier constant for rolling hash

    for (unsigned char c : word) {                                     // Process each character in the word
        hash = (hash * multiplier + c) % capacity;                     // Update hash: multiply, add char, mod by capacity
    }

    return hash;                                                       // Return final hash value within [0, capacity)
}




void HashTable::import(std::string path) {  // Import entries from a text file at given path
    if (path.find(".txt") == std::string::npos) {  // If ".txt" not found in path
        std::cerr << "Error: Please include the '.txt' extension in the filename.\n";  // Print error
        return;  // Abort import
    }
    std::ifstream fin(path);  // Open input file stream
    if (!fin.is_open()) {  // If file failed to open
        throw std::runtime_error("Could not open dictionary file: " + path);  // Throw error
    }
    std::string line, language;  // Buffers for lines and language header
    while (std::getline(fin, line)) {  // Read until first non-empty line
        if (!line.empty()) { language = line; break; }  // Capture language and stop
    }
    if (language.empty()) throw std::runtime_error("Dictionary file has no language header: " + path);  // Missing header
    unsigned long importedCount = 0;  // Counter for imported pairs
    while (std::getline(fin, line)) {  // Read each subsequent line
        if (line.empty()) continue;  // Skip empty
        auto pos = line.find(':');  // Find separator
        if (pos == std::string::npos) { std::cerr << "Warning: skipping malformed line: " << line << "\n"; continue; }  // Warn on bad line
        std::string word = line.substr(0, pos);  // Word before ':'
        std::istringstream meaningStream(line.substr(pos+1));  // Stream for meanings
        std::string meaning;  
        while (std::getline(meaningStream, meaning, ';')) {  // Split on ';'
            if (meaning.empty()) continue;  // Skip empty
            insert(word, meaning, language);  // Insert into table
            ++importedCount;  // Increment counter
        }
    }
    fin.close();  // Close file
    std::cout << importedCount << " " << language << " words have been imported successfully.\n";  // Report success
}



void HashTable::insert(string word, string meanings, string language) {
    // Let's make the word lowercase so our hash and comparisons are always consistent
    std::string normalizedWord = toLower(word);

    // If we've filled every bucket, bail out with an exception
    if (size == capacity) {
        throw std::overflow_error("HashTable is full — cannot insert new entry.");
    }

    // Compute the starting index via our rolling-hash function
    unsigned long idx         = hashCode(normalizedWord);
    unsigned long originalIdx = idx;         // Remember where we started
    long          firstTomb   = -1;         // Track the first deleted slot we see
    unsigned int  probe       = 0;          // We'll use this for quadratic probing

    while (true) {
        Entry* e = buckets[idx];             // Peek into the current bucket

        // 1) If it's empty, that's our spot (or resurrect a tombstone)
        if (e == nullptr) {
            unsigned long target = (firstTomb != -1 ? firstTomb : idx);
            buckets[target] = new Entry(word, meanings, language);
            ++size;                          // One more entry in the table

            // If we used a tombstone, mark it as live again
            if (firstTomb != -1) {
                buckets[target]->deleted = false;
            }

            return;                         // We're done inserting
        }

        // 2) If we hit a deleted marker, remember its first index
        if (e->deleted) {
            if (firstTomb == -1) {
                firstTomb = idx;
            }
        }
        // 3) If the word is already here, just add the new meanings/language
        else if (toLower(e->word) == normalizedWord) {
            e->addTranslation(meanings, language);
            return;                         // We've appended the translation, done
        }
        // 4) Otherwise, it's a true collision—note it and keep probing
        else {
            ++collisions;
        }

        // Move to the next spot using quadratic probing
        ++probe;
        idx = (originalIdx + probe * probe) % capacity;
        // And loop back to try again...
    }
}



void HashTable::find(string word) {
    std::string normalizedWord = toLower(word);  // Turn the search word lowercase for a fair, case-insensitive comparison
    unsigned long originalIdx = hashCode(normalizedWord);  // Compute where we’d start looking
    unsigned long idx = originalIdx;  // Our current probe index
    unsigned int comparisons = 0;     // Count how many buckets we've checked
    unsigned int probe = 0;           // Quadratic probing step count

    while (probe < capacity) {  // Don’t loop forever—only up to table size
        Entry* e = buckets[idx];  // Peek at the current bucket
        ++comparisons;            // We just looked at one more bucket

        if (e == nullptr) {  // If it’s empty, the word isn’t here
            std::cout << "'" << word << "' not found in the Dictionary.\n";  // Let the user know
            return;         // Stop searching
        }

        if (!e->deleted && toLower(e->word) == normalizedWord) {  // Found a live match?
            std::cout << "'" << word << "' found after " << comparisons << " comparisons.\n";  // Report success
            e->print();  // Show all translations we stored under this entry
            return;      // Done
        }

        // Otherwise, keep looking: move to the next spot via quadratic probing
        ++probe;
        idx = (originalIdx + probe * probe) % capacity;
    }

    // If we exit the loop, we’ve checked every possible spot
    std::cout << "'" << word << "' not found after " << comparisons << " comparisons.\n";
}

void HashTable::delWord(string word) {
    std::string normalizedWord = toLower(word);  // Normalize so hash matches how we inserted
    unsigned long originalIdx = hashCode(normalizedWord);  // Starting index
    unsigned long idx = originalIdx;  // Current probe position
    unsigned int probe = 0;           // Quadratic probe counter

    while (probe < capacity) {  // Only probe up to table size
        Entry* e = buckets[idx];  // Look at the bucket

        if (e == nullptr) {  // Empty means the word was never here
            std::cout << "'" << word << "' not found; nothing deleted.\n";
            return;  // Done
        }

        if (!e->deleted && toLower(e->word) == normalizedWord) {  // Live entry matches?
            e->deleted = true;  // Mark as deleted (tombstone)
            --size;             // Adjust our size count
            std::cout << "'" << word << "' has been successfully deleted from the Dictionary.\n";
            return;  // Done
        }

        // Not here yet, try the next probe spot
        ++probe;
        idx = (originalIdx + probe * probe) % capacity;
    }

    // Checked all spots, still no dice
    std::cout << "'" << word << "' not found; nothing deleted.\n";
}


// Deletes an entire translation of a word in a specific language from the hash table
void HashTable::delTranslation(std::string word, std::string language) {
    std::string normalizedWord = toLower(word);       // lower-case the word so we find it regardless of case
    std::string normalizedLang = toLower(language);   // same for the language identifier
    unsigned long originalIdx = hashCode(normalizedWord); // starting index from our hash function
    unsigned long idx = originalIdx;                  // current slot we’re inspecting
    unsigned int probe = 0;                           // probe count for quadratic probing

    while (probe < capacity) {                        // only probe up to table size
        Entry* e = buckets[idx];                      // peek at the current entry

        if (e == nullptr) {                           // if the slot’s empty, the word isn’t here
            std::cout << "Word '" << word << "' not found; no translations deleted.\n";
            return;                                   // bail out early
        }

        // if it’s a live entry and the words match, try to remove the language
        if (!e->deleted && toLower(e->word) == normalizedWord) {
            auto& translations = e->translations;     // reference to the vector of Translation
            // find any Translation matching our target language
            auto it = std::remove_if(translations.begin(), translations.end(),
                                     [&](const Translation& t) {
                                         return toLower(t.language) == normalizedLang;
                                     });

            if (it != translations.end()) {           // if we found at least one
                translations.erase(it, translations.end()); // erase the matching translations
                std::cout << "Translation has been successfully deleted from the Dictionary.\n";
            } else {                                  // no matching language found
                std::cout << "Translation in language '" << language 
                          << "' not found for word '" << word << "'.\n";
            }
            return;                                   // done either way
        }

        // not our entry, bump the probe and try next slot quadratically
        ++probe;
        idx = (originalIdx + probe * probe) % capacity;
    }

    // if we exit the loop, we never found the word
    std::cout << "Word '" << word << "' not found; no translations deleted.\n";
}


// Deletes a specific meaning for a word in a given language from the hash table
void HashTable::delMeaning(string word, string meaning, string language) {
    // Normalize all inputs to lowercase to ensure case-insensitive comparison and hashing
    std::string normalizedWord    = toLower(word);        // e.g., "Hello" -> "hello"
    std::string normalizedLang    = toLower(language);    // e.g., "Spanish" -> "spanish"
    std::string normalizedMeaning = toLower(meaning);     // e.g., "Hola" -> "hola"

    // Calculate the initial index using hashCode (quadratic probing will start from here)
    unsigned long originalIdx = hashCode(normalizedWord); // Hash the word to get its bucket index
    unsigned long idx         = originalIdx;              // Index we're currently checking
    unsigned int probe        = 0;                        // How many times we've probed

    // Try to find the word using quadratic probing, up to the total capacity of the table
    while (probe < capacity) {
        Entry* e = buckets[idx];  // Get the entry at this bucket (may be null)

        // (1) If the bucket is empty, there's no word to delete a meaning from
        if (e == nullptr) {
            std::cout << "Word '" << word << "' not found; no meaning deleted.\n";
            return;
        }

        // (2) If the entry is active (not deleted) and matches the target word
        if (!e->deleted && toLower(e->word) == normalizedWord) {
            // Now check if the word has any translations in the target language
            for (auto& t : e->translations) {
                // If we find a translation in the target language (case-insensitive match)
                if (toLower(t.language) == normalizedLang) {
                    // Search through the meanings list to find the exact meaning
                    auto it = std::find_if(t.meanings.begin(), t.meanings.end(),
                        [&](const std::string& m) {
                            return toLower(m) == normalizedMeaning;  // Compare meanings
                        });

                    // If we found the meaning in the target translation's list
                    if (it != t.meanings.end()) {
                        t.meanings.erase(it);  // Remove the meaning from the list

                        // Check if the translation has any meanings left after deletion
                        if (t.meanings.empty()) {
                            // If no meanings are left, remove the entire translation for that language
                            e->translations.erase(std::remove_if(e->translations.begin(),
                                                                 e->translations.end(),
                                                                 [&](const Translation& tr) {
                                                                     return toLower(tr.language) == normalizedLang;
                                                                 }),
                                                  e->translations.end());
                        }

                        // Successfully deleted the specific meaning (and maybe the whole translation)
                        std::cout << "Meaning '" << meaning << "' deleted successfully from language '"
                                  << language << "' for word '" << word << "'.\n";
                        return;
                    } else {
                        // If we didn't find the specific meaning in that language's list
                        std::cout << "Meaning '" << meaning << "' not found in language '"
                                  << language << "' for word '" << word << "'.\n";
                        return;
                    }
                }
            }

            // If we looped through all translations and didn't find the target language
            std::cout << "Translation in language '" << language << "' not found for word '"
                      << word << "'.\n";
            return;
        }

        // (3) Otherwise, this is not the word we're looking for — try the next bucket
        ++probe;  // Increase probe count for quadratic probing
        idx = (originalIdx + probe * probe) % capacity;  // Compute new index using quadratic probing
    }

    // (4) If we've searched the entire table and found nothing
    std::cout << "Word '" << word << "' not found; no meaning deleted.\n";
}



void HashTable::exportData(std::string language, std::string filePath) {
    std::ofstream fout(filePath); // Open the output file using the given file path
    if (!fout.is_open()) { // If the file cannot be opened, show an error message
        std::cerr << "Error: could not open file for export: " << filePath << "\n"; // Report failure to open the file
        return; // Exit the function early if the file cannot be opened
    }

    // 1) Write the language header
    fout << language << "\n"; // Write the specified language as the first line in the file
    unsigned long exportedCount = 0; // Initialize a counter to keep track of how many records are exported

    // 2) Iterate over every bucket
    for (unsigned int i = 0; i < capacity; ++i) { // Loop through all hash table buckets
        Entry* e = buckets[i]; // Get the entry stored in the current bucket

        // Skip empty slots or tombstones
        if (e == nullptr || e->deleted) continue; // If the entry is null or marked as deleted, skip to the next one

        // 3) Look for the requested language in this entry
        for (auto &t : e->translations) { // Loop through all translations of the current entry
            if (t.language == language) { // If the translation matches the requested language

                // 4) Join meanings with ';'
                std::ostringstream oss; // Create a string stream to format the meanings
                for (size_t m = 0; m < t.meanings.size(); ++m) { // Loop through all meanings
                    oss << t.meanings[m]; // Add the current meaning to the stream
                    if (m + 1 < t.meanings.size()) // If this is not the last meaning, add a separator
                        oss << "; "; // Add semicolon and space between meanings
                }

                // 5) Write "word:meaning1;meaning2;..."
                fout << e->word << ":" << oss.str() << "\n"; // Write the word followed by its meanings to the file
                ++exportedCount; // Increase the count of exported translations
                break;  // don't check other languages for this entry
            }
        }
    }

    fout.close(); // Close the output file after writing
    std::cout << exportedCount << " records have been successfully exported to " << filePath << "\n"; // Print how many records were exported
}

// Destructor
// -------------------------
HashTable::~HashTable() {
    // 1) Delete each Entry object
    for (unsigned int i = 0; i < capacity; ++i) { // Loop through all buckets in the hash table
        if (buckets[i] != nullptr) { // If a valid Entry object exists in the bucket
            delete buckets[i]; // Free the memory occupied by that Entry
            buckets[i] = nullptr; // Set the bucket to null to avoid dangling pointers
        }
    }

    // 2) Delete the buckets array itself
    delete[] buckets; // Free the memory allocated for the array of bucket pointers
}
