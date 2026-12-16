#pragma once

// search_service.hpp
//
// Autocomplete for the Explore search box, built on our Trie (include/trie.hpp).
//
// At start-up every word of every university's name, city and country goes into
// one Trie. Each word end remembers which university it came from and in which
// field. When the student types, each typed word is looked up as a PREFIX, so
// "tech mun" finds "Technical University of Munich" after a few letters.
//
// If a word has no prefix match at all, we try a typo-tolerant search on the same
// Trie (edit distance 1, or 2 for long words), so "Bocconni" still finds Bocconi.
//
// Steps for one query with W words, P = items found for a word:
//   1. normalize + split the query                          O(query length)
//   2. per word: findNode + collect everything under it     O(word length + P)
//      (or the fuzzy walk if nothing starts with that word)
//   3. keep universities that matched EVERY word (HashMap counts)   O(total P)
//   4. rank the survivors with our stable mergeSort         O(R log R)

#include <string>

#include "hashmap.hpp"
#include "trie.hpp"
#include "vector.hpp"
#include "models/university.hpp"

using namespace std;

// Where a word came from.
enum class SearchField { Name = 0, City = 1, Country = 2 };

// What the Trie stores at each word end.
struct SearchPosting {
    int university = -1;                    // index in the universities Vector
    SearchField field = SearchField::Name;
    int wordPosition = 0;                   // 0 = first word of that field
};

// One autocomplete suggestion.
struct SearchSuggestion {
    string slug;
    string name;
    string city;
    string country;
    string matchedOn;     // "name", "city" or "country" (best field that matched)
    bool corrected = false;   // true if a typo correction was needed
    int score = 0;        // higher is better (used for ranking)
};

struct SearchResult {
    string query;                       // the normalized query
    Vector<SearchSuggestion> suggestions;
    Vector<string> corrections;         // e.g. "bocconni -> bocconi"
    Vector<string> completions;         // whole words that complete the last typed word
};

class SearchService {
public:
    // Builds the Trie from the loaded universities. Call again if they change.
    void build(const Vector<University>& universities);

    // Up to limit suggestions for what the student has typed so far.
    SearchResult autocomplete(const string& rawQuery, int limit = 8) const;

    int wordCount() const { return trie.wordCount(); }
    int nodeCount() const { return trie.nodeCount(); }

private:
    Trie<SearchPosting> trie;
    Vector<University> universities;    // our own copy, so results never point at freed data
    Vector<string> normalizedNames;     // normalizeText(name) for each university

    void addField(int university, SearchField field, const string& text);
};
