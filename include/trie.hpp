// Trie<T>
//
// A trie (prefix tree) stores words letter by letter. Every path from the root
// spells the start of some word, so all words that begin with "tec" sit under the
// same node. That makes prefix search (autocomplete) cost O(length of the prefix)
// to find the node, plus the size of the answer, no matter how many words we store.
//
// Example: after inserting "tech", "technical" and "texas":
//
//   (root) - t - e - c - h* - n - i - c - a - l*
//                 |
//                 x - a - s*            (* = a word ends here)
//
// Each word end keeps a list of items of type T (for example, which university the
// word came from), so the same word can point to many things.
//
// Design choices (and why):
// - Alphabet of 37 symbols: a-z, 0-9 and the space. Text is first cleaned by
//   normalizeText(), which lowercases it and turns accents into plain letters
//   ("Zürich" -> "zurich", "Université" -> "universite").
// - Each node keeps a fixed array of 37 child indexes. Finding a child is one array
//   access, O(1), instead of a search. It uses more memory than a map per node,
//   but our word lists are small and lookups stay constant-time.
// - Nodes are  in one Vector and point to each other by index, not by pointer.
//   So there is nothing to delete by hand, copying a Trie just copies the Vector,
//   and the Vector can grow without breaking any links.
//
// Costs (L = length of the word or prefix, K = alphabet size 37):
//   insert / contains            O(L)
//   collect all items under a prefix   O(L + nodes visited)
//   fuzzy search (edit distance d)     O(L x nodes visited); whole branches are
//                                      skipped as soon as they are more than d edits away
#ifndef TRIE_HPP
#define TRIE_HPP

#include <cstddef>
#include <stdexcept>
#include <string>
#include "vector.hpp"

// Removed "using namespace std;" so this header does not pollute every file that includes it.

// Lowercases text, turns common accented letters into plain ones, and turns every
// other character (punctuation, dashes, brackets) into a space. Spaces are squeezed,
// so the result is words separated by single spaces.
inline std::string normalizeText(const std::string& text);

// Splits normalized text into its words.
inline Vector<std::string> splitWords(const std::string& normalized);

// One result of fuzzySearch: a stored word close to the one we asked for.
struct FuzzyHit {
    std::string word;     // the stored word
    int distance;    // how many letters were added, removed or changed
    int node;        // the node where the word ends (use itemsAt(node))
};

template <typename T>
class Trie {
public:
    static const int ALPHABET = 37;    // a-z, 0-9, space

    Trie();

    // Adds a word (already normalized) and attaches item to its end.
    // Letters outside the alphabet are skipped. Returns the node where the word ends.
    int insert(const std::string& word, const T& item);

    bool contains(const std::string& word) const;           // is this exact word stored?

    // The node reached by following prefix from the root, or -1 if no word starts so.
    int findNode(const std::string& prefix) const;

    // Puts the items of every word that starts with prefix into out
    // (alphabetical order of the words). Stops after limit items (-1 = no limit).
    void collectPrefix(const std::string& prefix, Vector<T>& out, int limit = -1) const;

    // Words that start with prefix, alphabetically, at most limit of them.
    Vector<std::string> wordsWithPrefix(const std::string& prefix, int limit = 10) const;

    // Every stored word within maxDistance edits of word (Levenshtein distance),
    // found by walking the trie once and keeping one row of the edit-distance table per node.
    Vector<FuzzyHit> fuzzySearch(const std::string& word, int maxDistance) const;

    const Vector<T>& itemsAt(int node) const;           // items attached at a word end
    bool isWordEnd(int node) const;

    // Low-level traversal helpers.
    int root() const { return 0; }
    int child(int node, int letter) const;               // -1 if there is no such child
    int nodeCount() const;
    int wordCount() const;
    static int letterIndex(char c);                      // 'a'->0 ... '9'->35, ' '->36, other -> -1
    static char letterAt(int index);

private:
    struct Node {
        int next[ALPHABET];   // child index for each letter, -1 = none
        bool wordEnd;
        Vector<T> items;
        Node();
    };

    Vector<Node> nodes;    // nodes[0] is the root
    int words;             // number of different words stored

    void collectFrom(int node, Vector<T>& out, int limit) const;
    void wordsFrom(int node, std::string& path, Vector<std::string>& out, int limit) const;
    void fuzzyFrom(int node, char letter, const std::string& word, const Vector<int>& prevRow,
                   int maxDistance, std::string& path, Vector<FuzzyHit>& out) const;
};

#include "trie.tpp"   // function bodies

#endif
