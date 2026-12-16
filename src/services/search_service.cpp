// search_service.cpp
// Trie-based autocomplete for universities. See search_service.hpp for the idea.

#include "services/search_service.hpp"

#include "mergesort.hpp"

namespace {

// What we learn about one university while going through the query words.
struct Match {
    int wordsMatched = 0;     // how many query words (in order) this university matched
    int nameWords = 0;        // how many of them matched inside the NAME
    int lastNameWord = -1;    // last query word counted in nameWords (avoid counting twice)
    int bestField = 3;        // smallest SearchField seen (0 = name is best)
    bool startsName = false;  // the first query word starts the university's name
    bool corrected = false;   // a typo correction was needed for some word
};

bool startsWith(const string& text, const string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

const char* fieldName(int field) {
    if (field == 0) return "name";
    if (field == 1) return "city";
    return "country";
}

}  // namespace

void SearchService::addField(int university, SearchField field, const string& text) {
    Vector<string> words = splitWords(normalizeText(text));
    for (int i = 0; i < words.size(); i++) {
        SearchPosting posting;
        posting.university = university;
        posting.field = field;
        posting.wordPosition = i;
        trie.insert(words[i], posting);
    }
}

void SearchService::build(const Vector<University>& list) {
    trie = Trie<SearchPosting>();          // start from an empty trie
    universities = list;
    normalizedNames = Vector<string>();
    for (int i = 0; i < universities.size(); i++) {
        normalizedNames.push_back(normalizeText(universities[i].name));
        addField(i, SearchField::Name, universities[i].name);
        addField(i, SearchField::City, universities[i].city);
        addField(i, SearchField::Country, universities[i].country);
    }
}

SearchResult SearchService::autocomplete(const string& rawQuery, int limit) const {
    SearchResult result;
    result.query = normalizeText(rawQuery);
    Vector<string> words = splitWords(result.query);
    if (words.size() == 0) return result;

    HashMap<int, Match> matches;

    for (int w = 0; w < words.size(); w++) {
        const string& word = words[w];

        // 1. Normal case: everything stored under this prefix.
        Vector<SearchPosting> found;
        trie.collectPrefix(word, found);
        bool fixed = false;

        // 2. Nothing starts like this: maybe a typo. Only try for 3+ letters,
        //    otherwise almost every short word is "close".
        if (found.size() == 0 && word.size() >= 3) {
            int maxDistance = word.size() >= 7 ? 2 : 1;
            Vector<FuzzyHit> hits = trie.fuzzySearch(word, maxDistance);
            int best = maxDistance + 1;
            for (int i = 0; i < hits.size(); i++)
                if (hits[i].distance < best) best = hits[i].distance;
            for (int i = 0; i < hits.size(); i++) {
                if (hits[i].distance != best) continue;          // keep only the closest words
                const Vector<SearchPosting>& items = trie.itemsAt(hits[i].node);
                for (int j = 0; j < items.size(); j++) found.push_back(items[j]);
                if (result.corrections.size() < 3)
                    result.corrections.push_back(word + " -> " + hits[i].word);
            }
            fixed = true;
        }

        // 3. Count this word for each university. A university survives only if it
        //    matched every word so far (wordsMatched == w before this word).
        for (int i = 0; i < found.size(); i++) {
            const SearchPosting& p = found[i];
            Match* m = matches.get(p.university);
            if (m == nullptr) {
                if (w != 0) continue;               // missed an earlier word: out
                matches.insert(p.university, Match());
                m = matches.get(p.university);
            }
            if (m->wordsMatched < w) continue;      // missed an earlier word: out
            if (m->wordsMatched == w) m->wordsMatched = w + 1;   // first posting for this word

            int field = (int)p.field;
            if (field < m->bestField) m->bestField = field;
            if (p.field == SearchField::Name && m->lastNameWord != w) {
                m->nameWords++;
                m->lastNameWord = w;
            }
            if (w == 0 && p.field == SearchField::Name && p.wordPosition == 0) m->startsName = true;
            if (fixed) m->corrected = true;
        }
    }

    // 4. Survivors -> suggestions with a score.
    Vector<SearchSuggestion> list;
    int needed = words.size();
    const Vector<University>& unis = universities;
    const Vector<string>& names = normalizedNames;
    const string& query = result.query;
    matches.forEach([&](const int& index, const Match& m) {
        if (m.wordsMatched != needed) return;
        SearchSuggestion s;
        s.slug = unis[index].slug;
        s.name = unis[index].name;
        s.city = unis[index].city;
        s.country = unis[index].country;
        s.matchedOn = fieldName(m.bestField);
        s.corrected = m.corrected;
        s.score = m.nameWords * 10;
        if (m.startsName) s.score += 15;
        if (startsWith(names[index], query)) s.score += 30;   // whole query starts the name
        if (m.corrected) s.score -= 20;
        list.push_back(s);
    });

    // Best score first; ties: shorter name, then A-Z. mergeSort is stable.
    mergeSort(list, [](const SearchSuggestion& a, const SearchSuggestion& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.name.size() != b.name.size()) return a.name.size() < b.name.size();
        return a.name < b.name;
    });

    for (int i = 0; i < list.size() && i < limit; i++) result.suggestions.push_back(list[i]);

    // Whole-word completions of the last word ("tec" -> "technical", "technology").
    const string& last = words[words.size() - 1];
    if (trie.findNode(last) != -1) result.completions = trie.wordsWithPrefix(last, 5);
    return result;
}
