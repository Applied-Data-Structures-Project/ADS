
#pragma once

#include <string>

#include "vector.hpp"
#include "hashmap.hpp"
#include "models/university.hpp"
#include "repo/university_repo.hpp"

using namespace std;



class SimilarUniversity {
public:
    int index = -1;
    double score= 0.0;
    int comparedWeight = 0;
    Vector<string> reasons;
};


// This class manages data and searching.
class UniversityService {

private:
    UniversityRepo& repo;  // Reads university data from SQLite

    // Stores all universities in our vector.
    Vector<University> universities;

    // Stores each university slug and its position in the vector.
    HashMap<string, int> universityIndex;

public:
    // Constructor: receives the university repository.
    UniversityService(UniversityRepo& repository);

    // Loads all universities and creates the HashMap.
    bool loadAll();

    // Returns the number of universities.
    int count();

    // Returns all loaded universities (read-only reference).
    const Vector<University>& all() const;

    // Finds one university using its unique slug.
    const University* find(string slug);

    // Searches universities by name.
    Vector<University> search(string name, string country, string region);
    
    Vector<SimilarUniversity> similar(const string& slug);


};
