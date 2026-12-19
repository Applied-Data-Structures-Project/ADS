// trie.tpp: the bodies of the functions declared in trie.hpp.
// Templates must be visible wherever they are used, so trie.hpp includes this
// file at its end instead of compiling it as a separate .cpp.
// Do not include this file directly; include "trie.hpp".

// ---------- text cleaning ----------

// Plain letter for the second byte of a 2-byte UTF-8 letter that starts with 0xC3
// (the Latin-1 accented letters: À..ÿ). Returns 0 if we don't map it.
inline char foldLatin1(unsigned char second) {
    // 0x80-0x9F are capitals (À..ß), 0xA0-0xBF are small letters (à..ÿ).
    // Both halves use the same pattern, so fold capitals onto small letters first.
    if (second == 0x9F) return 's';                 // ß -> s (close enough for search)
    unsigned char s = (second >= 0x80 && second <= 0x9E) ? (unsigned char)(second + 0x20) : second;
    if (s >= 0xA0 && s <= 0xA5) return 'a';         // à á â ã ä å
    if (s == 0xA6) return 'a';                      // æ
    if (s == 0xA7) return 'c';                      // ç
    if (s >= 0xA8 && s <= 0xAB) return 'e';         // è é ê ë
    if (s >= 0xAC && s <= 0xAF) return 'i';         // ì í î ï
    if (s == 0xB1) return 'n';                      // ñ
    if ((s >= 0xB2 && s <= 0xB6) || s == 0xB8) return 'o';   // ò ó ô õ ö ø
    if (s >= 0xB9 && s <= 0xBC) return 'u';         // ù ú û ü
    if (s == 0xBD || s == 0xBF) return 'y';         // ý ÿ
    return 0;
}

inline std::string normalizeText(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool lastWasSpace = true;   // so we never start with a space
    for (std::size_t i = 0; i < text.size(); i++) {
        unsigned char c = (unsigned char)text[i];
        char plain = 0;
        if (c >= 'A' && c <= 'Z') plain = (char)(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) plain = (char)c;
        else if (c == '\'') continue;                       // "king's" -> "kings"
        else if (c == 0xC3 && i + 1 < text.size()) {      // accented Latin letter
            plain = foldLatin1((unsigned char)text[i + 1]);
            i++;
        } else if (c >= 0xC4 && c <= 0xDF && i + 1 < text.size()) {
            // Other 2-byte letters (ł, ş, ő, ...): we can't fold them all, so treat
            // them as a word break.
            i++;
        } else if (c >= 0xE0 && c <= 0xEF) {
            i += 2;                                         // 3-byte character, e.g. a dash
        } else if (c >= 0xF0) {
            i += 3;                                         // 4-byte character, e.g. an emoji
        }

        if (plain != 0) {
            out += plain;
            lastWasSpace = false;
        } else if (!lastWasSpace) {
            out += ' ';
            lastWasSpace = true;
        }
    }
    if (!out.empty() && out[out.size() - 1] == ' ') out.erase(out.size() - 1);
    return out;
}

inline Vector<std::string> splitWords(const std::string& normalized) {
    Vector<std::string> words;
    std::string current;
    for (std::size_t i = 0; i < normalized.size(); i++) {
        if (normalized[i] == ' ') {
            if (!current.empty()) words.push_back(current);
            current.clear();
        } else {
            current += normalized[i];
        }
    }
    if (!current.empty()) words.push_back(current);
    return words;
}

// ---------- letters ----------

template <typename T>
int Trie<T>::letterIndex(char c) {
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == ' ') return 36;
    return -1;
}

template <typename T>
char Trie<T>::letterAt(int index) {
    if (index < 26) return (char)('a' + index);
    if (index < 36) return (char)('0' + index - 26);
    return ' ';
}

// ---------- building ----------

template <typename T>
Trie<T>::Node::Node() : wordEnd(false) {
    for (int i = 0; i < ALPHABET; i++) next[i] = -1;
}

template <typename T>
Trie<T>::Trie() : words(0) {
    nodes.push_back(Node());   // the root
}

template <typename T>
int Trie<T>::insert(const std::string& word, const T& item) {
    int current = 0;
    for (std::size_t i = 0; i < word.size(); i++) {
        int letter = letterIndex(word[i]);
        if (letter < 0) continue;
        if (nodes[current].next[letter] == -1) {
            // Save the new index BEFORE push_back: push_back may move the array,
            // so we never keep a reference to a node across it.
            int created = nodes.size();
            nodes.push_back(Node());
            nodes[current].next[letter] = created;
        }
        current = nodes[current].next[letter];
    }
    if (current == 0) return -1;             // empty word: nothing to store
    if (!nodes[current].wordEnd) {
        nodes[current].wordEnd = true;
        words++;
    }
    nodes[current].items.push_back(item);
    return current;
}

// ---------- searching ----------

template <typename T>
int Trie<T>::findNode(const std::string& prefix) const {
    int current = 0;
    for (std::size_t i = 0; i < prefix.size(); i++) {
        int letter = letterIndex(prefix[i]);
        if (letter < 0) continue;
        current = nodes[current].next[letter];
        if (current == -1) return -1;        // no stored word starts like this
    }
    return current;
}

template <typename T>
bool Trie<T>::contains(const std::string& word) const {
    int node = findNode(word);
    return node > 0 && nodes[node].wordEnd;
}

template <typename T>
void Trie<T>::collectPrefix(const std::string& prefix, Vector<T>& out, int limit) const {
    int node = findNode(prefix);
    if (node == -1) return;
    collectFrom(node, out, limit);
}

// Depth-first walk of everything below node. Children are visited a..z, 0..9,
// so the words come out in alphabetical order.
template <typename T>
void Trie<T>::collectFrom(int node, Vector<T>& out, int limit) const {
    if (limit >= 0 && out.size() >= limit) return;
    const Node& n = nodes[node];
    if (n.wordEnd) {
        for (int i = 0; i < n.items.size(); i++) {
            if (limit >= 0 && out.size() >= limit) return;
            out.push_back(n.items[i]);
        }
    }
    for (int letter = 0; letter < ALPHABET; letter++) {
        if (n.next[letter] != -1) collectFrom(n.next[letter], out, limit);
    }
}

template <typename T>
Vector<std::string> Trie<T>::wordsWithPrefix(const std::string& prefix, int limit) const {
    Vector<std::string> out;
    int node = findNode(prefix);
    if (node == -1) return out;
    std::string path = prefix;
    wordsFrom(node, path, out, limit);
    return out;
}

template <typename T>
void Trie<T>::wordsFrom(int node, std::string& path, Vector<std::string>& out, int limit) const {
    if (out.size() >= limit) return;
    if (nodes[node].wordEnd) out.push_back(path);
    for (int letter = 0; letter < ALPHABET; letter++) {
        int nextNode = nodes[node].next[letter];
        if (nextNode == -1) continue;
        path += letterAt(letter);
        wordsFrom(nextNode, path, out, limit);
        path.erase(path.size() - 1);
    }
}

// ---------- fuzzy search (typo tolerance) ----------
//
// The edit distance between the query and a stored word is normally filled in as
// a table: one row per letter of the stored word. Words that share a prefix share
// the first rows of that table, and in a trie they also share the first nodes.
// So we walk the trie and compute ONE new row per node from its parent's row.
// If every number in a row is already bigger than maxDistance, no word below this
// node can be close enough, so the whole branch is skipped.

template <typename T>
Vector<FuzzyHit> Trie<T>::fuzzySearch(const std::string& word, int maxDistance) const {
    Vector<FuzzyHit> out;
    int columns = (int)word.size() + 1;
    Vector<int> firstRow(columns);
    for (int i = 0; i < columns; i++) firstRow[i] = i;   // turning "" into word[0..i) takes i insertions

    std::string path;
    for (int letter = 0; letter < ALPHABET; letter++) {
        int nextNode = nodes[0].next[letter];
        if (nextNode == -1) continue;
        path += letterAt(letter);
        fuzzyFrom(nextNode, letterAt(letter), word, firstRow, maxDistance, path, out);
        path.erase(path.size() - 1);
    }
    return out;
}

template <typename T>
void Trie<T>::fuzzyFrom(int node, char letter, const std::string& word, const Vector<int>& prevRow,
                        int maxDistance, std::string& path, Vector<FuzzyHit>& out) const {
    int columns = (int)word.size() + 1;
    Vector<int> row(columns);
    row[0] = prevRow[0] + 1;
    int smallest = row[0];
    for (int i = 1; i < columns; i++) {
        int insertCost = row[i - 1] + 1;
        int deleteCost = prevRow[i] + 1;
        int replaceCost = prevRow[i - 1] + (word[i - 1] == letter ? 0 : 1);
        int best = insertCost < deleteCost ? insertCost : deleteCost;
        if (replaceCost < best) best = replaceCost;
        row[i] = best;
        if (best < smallest) smallest = best;
    }

    if (nodes[node].wordEnd && row[columns - 1] <= maxDistance) {
        FuzzyHit hit;
        hit.word = path;
        hit.distance = row[columns - 1];
        hit.node = node;
        out.push_back(hit);
    }
    if (smallest > maxDistance) return;   // prune: this branch can only get worse

    for (int l = 0; l < ALPHABET; l++) {
        int nextNode = nodes[node].next[l];
        if (nextNode == -1) continue;
        path += letterAt(l);
        fuzzyFrom(nextNode, letterAt(l), word, row, maxDistance, path, out);
        path.erase(path.size() - 1);
    }
}

// ---------- small getters ----------

template <typename T>
const Vector<T>& Trie<T>::itemsAt(int node) const {
    // Bounds check so passing -1 (e.g. from findNode) throws instead of reading out of bounds.
    if (node < 0 || node >= nodes.size()) throw std::out_of_range("Trie node index out of range");
    return nodes[node].items;
}

template <typename T>
bool Trie<T>::isWordEnd(int node) const { return node > 0 && node < nodes.size() && nodes[node].wordEnd; }

template <typename T>
int Trie<T>::child(int node, int letter) const {
    // Bounds check node and letter so invalid indexes return -1 instead of crashing.
    if (node < 0 || node >= nodes.size() || letter < 0 || letter >= ALPHABET) return -1;
    return nodes[node].next[letter];
}

template <typename T>
int Trie<T>::nodeCount() const { return nodes.size(); }

template <typename T>
int Trie<T>::wordCount() const { return words; }
