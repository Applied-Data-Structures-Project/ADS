// university_service.cpp
// Loads partner universities into a Vector and slug HashMap, supports lookup/filtering,
// and ranks similar universities using our custom Max-Heap.

#include "services/university_service.hpp"

#include <cctype> // Needed to convert letters to lowercase.
#include "heap.hpp"


using namespace std;

// Constructor: connect the service to the repository.
UniversityService::UniversityService(UniversityRepo& repository)
    : repo(repository) {
}

// Load universities and build the HashMap.
bool UniversityService::loadAll() {

    // Read all universities from SQLite.
    if (!repo.loadUniversities(universities)) {
        return false;
    }

    // Go through each university in the Vector.
    for (int i = 0; i < universities.size(); i++) {

        // Get the university's unique slug.
        string slug = universities[i].slug;

        // Store the slug as the key and vector position as the value.
        universityIndex.insert(slug, i);
    }

    return true;
}

// Return the total number of universities.
int UniversityService::count() {
    return universities.size();
}

const Vector<University>& UniversityService::all() const {
    return universities;
}

// Find one university using the HashMap.
const University* UniversityService::find(string slug) {

    // Get the position of the university in the vector.
    int* index = universityIndex.get(slug);

    // Return nullptr if the university was not found.
    if (index == nullptr) {
        return nullptr;
    }

    // Return the university stored at that position.
    return &universities[*index];
}

static string toLowercase(string text) {

    for (size_t i = 0; i < text.length(); i++) {
        text[i] = tolower((unsigned char)text[i]);
    }

    return text;
}


// Search university names.
Vector<University> UniversityService::search(string name, string country, string region) {

    // Store the universities that match the search.
    Vector<University> results;

    
    // Convert the search inputs to lowercase. This allows students to search without matching capital letters.
       name = toLowercase(name);
       country = toLowercase(country);
       region = toLowercase(region);
    
    
    // Go through all universities one by one.
    for (int i = 0; i < universities.size(); i++) {
        
        // Get the university we are currently checking.
           const University& u = universities[i];
        
        
        // Compare lowercase values to ignore capitalization.
               string universityName = toLowercase(u.name);
               string universityCountry = toLowercase(u.country);
               string universityRegion = toLowercase(u.region);

        // Check whether the university name contains the search text. If name is empty, every university matches this condition.
               bool nameMatches =
                   universityName.find(name) != string::npos;

               // Check whether the country matches the selected country. If country is empty, we include universities from all countries.
               bool countryMatches =
                   country == "" || universityCountry == country;

               // Check whether the region matches the selected region. If region is empty, we include universities from all regions.
               bool regionMatches =
                   region == "" || universityRegion == region;

        
        // Only include universities that satisfy all three conditions.
               if (nameMatches && countryMatches && regionMatches) {
                   results.push_back(u);
        }
    }

    // Return all matching universities.
    return results;
}


// Read a JSON list such as ["Business", "Economics"].
static Vector<string> readList(const string& json) {

    Vector<string> words;
    int i = 0;

    while (i < (int)json.size() &&
           isspace((unsigned char)json[i])) {
        i++;
    }

    if (i == (int)json.size() || json[i++] != '[') {
        return words;
    }

    while (i < (int)json.size()) {

        while (i < (int)json.size() &&
               (isspace((unsigned char)json[i]) ||
                json[i] == ',')) {
            i++;
        }

        if (i == (int)json.size() || json[i] == ']') {
            break;
        }

        if (json[i] != '"') {
            return Vector<string>();
        }

        i++;
        string word;
        bool closed = false;

        while (i < (int)json.size()) {

            char c = json[i++];

            if (c == '"') {
                closed = true;
                break;
            }

            if (c == '\\' && i < (int)json.size()) {
                c = json[i++];
            }

            word += (char)tolower((unsigned char)c);
        }

        if (!closed) {
            return Vector<string>();
        }

        words.push_back(word);
    }

    return words;
}


// Check whether a word exists in a list.
static bool hasWord(
    const Vector<string>& words,
    const string& word
) {
    for (int i = 0; i < words.size(); i++) {
        if (words[i] == word) {
            return true;
        }
    }

    return false;
}


// Calculate the overlap between two lists.
static double overlap(
    const Vector<string>& a,
    const Vector<string>& b,
    bool allowAll = false
) {
    if (a.size() == 0 || b.size() == 0) {
        return 0;
    }

    // ALL means the university accepts a broad range of majors.
    if (allowAll && hasWord(a, "all") &&
        hasWord(b, "all")) {
        return 1;
    }

    if (allowAll &&
        (hasWord(a, "all") || hasWord(b, "all"))) {
        return 0.5;
    }

    int shared = 0;
    int totalA = 0;
    int totalB = 0;

    // Count unique items in the first list.
    for (int i = 0; i < a.size(); i++) {

        bool seen = false;

        for (int j = 0; j < i; j++) {
            if (a[j] == a[i]) {
                seen = true;
            }
        }

        if (seen) {
            continue;
        }

        totalA++;

        if (hasWord(b, a[i])) {
            shared++;
        }
    }

    // Count unique items in the second list.
    for (int i = 0; i < b.size(); i++) {

        bool seen = false;

        for (int j = 0; j < i; j++) {
            if (b[j] == b[i]) {
                seen = true;
            }
        }

        if (!seen) {
            totalB++;
        }
    }

    return double(shared) /
           (totalA + totalB - shared);
}


// Find the five most similar universities.
Vector<SimilarUniversity> UniversityService::similar(
    const string& slug
) {
    Vector<SimilarUniversity> results;

    // Find the university the student opened.
    const University* selected = find(slug);

    if (selected == nullptr) {
        return results;
    }

    Vector<SimilarUniversity> candidates;
    Heap<PriorityItem> heap;

    Vector<string> baseMajors =
        readList(selected->eligibleMajorsJson);

    Vector<string> baseTerms =
        readList(selected->availableTermsJson);


    // Compare the selected university with all others.
    for (int i = 0; i < universities.size(); i++) {

        const University& u = universities[i];

        if (u.slug == slug) {
            continue;
        }

        SimilarUniversity match;
        match.index = i;


        // 1. Compare majors (30 points).
        Vector<string> majors =
            readList(u.eligibleMajorsJson);

        if (baseMajors.size() > 0 && majors.size() > 0) {

            match.comparedWeight += 30;

            double value =
                overlap(baseMajors, majors, true);

            match.score += 30 * value;

            if (value > 0) {
                match.reasons.push_back(
                    "Similar academic options"
                );
            }
        }


        // 2. Compare semesters (20 points).
        Vector<string> terms =
            readList(u.availableTermsJson);

        if (baseTerms.size() > 0 && terms.size() > 0) {

            match.comparedWeight += 20;

            double value = overlap(baseTerms, terms);

            match.score += 20 * value;

            if (value > 0) {
                match.reasons.push_back(
                    "Matching exchange semesters"
                );
            }
        }


        // 3. Compare regions (15 points).
        if (!selected->region.empty() &&
            !u.region.empty()) {

            match.comparedWeight += 15;

            if (toLowercase(selected->region) ==
                toLowercase(u.region)) {

                match.score += 15;
                match.reasons.push_back("Same region");
            }
        }


        // 4. Compare countries (10 points).
        if (!selected->country.empty() &&
            !u.country.empty()) {

            match.comparedWeight += 10;

            if (toLowercase(selected->country) ==
                toLowercase(u.country)) {

                match.score += 10;
                match.reasons.push_back("Same country");
            }
        }


        // 5. Compare living costs (15 points).
        if (selected->livingCostUsdEst > 0 &&
            u.livingCostUsdEst > 0) {

            match.comparedWeight += 15;

            double a = selected->livingCostUsdEst;
            double b = u.livingCostUsdEst;

            double value;

            if (a < b) {
                value = a / b;
            } else {
                value = b / a;
            }

            match.score += 15 * value;

            if (value >= 0.8) {
                match.reasons.push_back(
                    "Similar living costs"
                );
            }
        }


        // 6. Compare GPA requirements (10 points).
        if (selected->minGpa >= 0 &&
            u.minGpa >= 0) {

            match.comparedWeight += 10;

            double difference =
                selected->minGpa - u.minGpa;

            if (difference < 0) {
                difference = -difference;
            }

            double value = 1 - difference;

            if (value < 0) {
                value = 0;
            }

            match.score += 10 * value;

            if (value >= 0.8) {
                match.reasons.push_back(
                    "Similar GPA requirements"
                );
            }
        }


        // Skip universities with too little data.
        if (match.comparedWeight < 40 ||
            match.score <= 0) {
            continue;
        }


        // Adjust the score when information is missing.
        double coverage =
            match.comparedWeight / 100.0;

        match.score =
            match.score / match.comparedWeight *
            100 * (0.7 + 0.3 * coverage);


        // Add this university to the Max-Heap.
        int position = candidates.size();

        candidates.push_back(match);

        heap.push(
            PriorityItem(position, match.score, i)
        );
    }


    // Get the five highest-scoring universities.
    PriorityItem top;

    while (results.size() < 5 && heap.pop(top)) {
        results.push_back(candidates[top.id]);
    }

    return results;
}
