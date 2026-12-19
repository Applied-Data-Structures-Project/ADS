// test_search.cpp
// Tests for the Trie (include/trie.hpp) and Trie-based autocomplete (SearchService).

#include <cstdio>
#include <string>

#include "trie.hpp"
#include "services/search_service.hpp"
#include "test_helpers.hpp"

using namespace std;

static University uni(const string& slug, const string& name, const string& city, const string& country) {
    University u;
    u.slug = slug;
    u.name = name;
    u.city = city;
    u.country = country;
    return u;
}

int main() {
    printf("Text cleaning\n");
    CHECK(normalizeText("Universität Zürich") == "universitat zurich", "accents become plain letters");
    CHECK(normalizeText("  King's College -- London! ") == "kings college london", "punctuation and extra spaces removed");
    CHECK(normalizeText("ÉCOLE") == "ecole", "accented capitals are lowercased");
    Vector<string> words = splitWords("a bb ccc");
    CHECK(words.size() == 3 && words[2] == "ccc", "splitWords splits on spaces");

    printf("Trie basics\n");
    Trie<int> t;
    t.insert("tech", 1);
    t.insert("technical", 2);
    t.insert("texas", 3);
    t.insert("tech", 4);                       // same word, second item
    CHECK(t.wordCount() == 3, "three different words");
    CHECK(t.contains("tech") && !t.contains("te"), "contains finds whole words only");
    CHECK(t.findNode("tex") != -1 && t.findNode("tez") == -1, "findNode follows prefixes");
    CHECK(t.itemsAt(t.findNode("tech")).size() == 2, "one word can keep many items");

    Vector<int> under;
    t.collectPrefix("tec", under);
    CHECK(under.size() == 3, "prefix 'tec' reaches tech (x2) and technical");
    Vector<int> limited;
    t.collectPrefix("te", limited, 2);
    CHECK(limited.size() == 2, "collectPrefix respects the limit");
    Vector<int> none;
    t.collectPrefix("zzz", none);
    CHECK(none.size() == 0, "unknown prefix gives nothing");

    Vector<string> done = t.wordsWithPrefix("te", 10);
    CHECK(done.size() == 3 && done[0] == "tech" && done[1] == "technical" && done[2] == "texas",
          "completions come out in alphabetical order");

    printf("Fuzzy search\n");
    Trie<int> f;
    f.insert("bocconi", 1);
    f.insert("boston", 2);
    f.insert("bologna", 3);
    Vector<FuzzyHit> hits = f.fuzzySearch("bocconni", 1);
    CHECK(hits.size() == 1 && hits[0].word == "bocconi" && hits[0].distance == 1, "one extra letter is found");
    hits = f.fuzzySearch("bostn", 1);
    CHECK(hits.size() == 1 && hits[0].word == "boston", "one missing letter is found");
    hits = f.fuzzySearch("bxlogna", 1);
    CHECK(hits.size() == 1 && hits[0].word == "bologna", "one wrong letter is found");
    hits = f.fuzzySearch("paris", 1);
    CHECK(hits.size() == 0, "a far word is not found");
    hits = f.fuzzySearch("bo", 5);
    CHECK(hits.size() == 3, "a big distance finds every word");

    printf("Autocomplete\n");
    Vector<University> list;
    list.push_back(uni("tum", "Technical University of Munich", "München", "Germany"));
    list.push_back(uni("bocconi", "Bocconi University", "Milan", "Italy"));
    list.push_back(uni("uzh", "Universität Zürich", "Zürich", "Switzerland"));
    list.push_back(uni("ttu", "Texas Tech University", "Lubbock", "United States"));
    list.push_back(uni("polimi", "Politecnico di Milano", "Milan", "Italy"));
    SearchService search;
    search.build(list);
    CHECK(search.wordCount() > 10, "every word of every name, city and country is stored");

    SearchResult r = search.autocomplete("tech");
    CHECK(r.suggestions.size() == 2, "'tech' matches two universities");
    CHECK(r.suggestions.size() == 2 && r.suggestions[0].slug == "tum",
          "name that STARTS with the query is ranked first");

    r = search.autocomplete("tech mun");
    CHECK(r.suggestions.size() == 1 && r.suggestions[0].slug == "tum", "every typed word must match");

    r = search.autocomplete("milan");
    CHECK(r.suggestions.size() == 2, "city words are searched too");
    bool polimiFirst = r.suggestions.size() == 2 && r.suggestions[0].slug == "polimi";
    CHECK(polimiFirst, "a name match beats a city-only match");

    r = search.autocomplete("Zurich");
    CHECK(r.suggestions.size() == 1 && r.suggestions[0].slug == "uzh", "typing without the accent still works");

    r = search.autocomplete("Bocconni");
    CHECK(r.suggestions.size() == 1 && r.suggestions[0].slug == "bocconi" && r.suggestions[0].corrected,
          "a typo is corrected");
    CHECK(r.corrections.size() == 1 && r.corrections[0] == "bocconni -> bocconi", "the correction is reported");

    r = search.autocomplete("ger");
    CHECK(r.suggestions.size() == 1 && r.suggestions[0].matchedOn == "country", "country match is labelled");

    r = search.autocomplete("tec");
    CHECK(r.completions.size() == 2 && r.completions[0] == "tech" && r.completions[1] == "technical",
          "word completions for the last word");

    r = search.autocomplete("u", 2);
    CHECK(r.suggestions.size() == 2, "limit caps the number of suggestions");

    r = search.autocomplete("   ");
    CHECK(r.suggestions.size() == 0, "an empty query gives nothing");

    r = search.autocomplete("xyzxyz");
    CHECK(r.suggestions.size() == 0, "nonsense gives nothing");

    if (failures > 0) {
        printf("SOME FAILED (%d failed)\n", failures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
