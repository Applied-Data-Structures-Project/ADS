#pragma once
#include <iostream>
// Replaced <algorithm> with <cmath> so we avoid pulling STL algorithms (std::max uses a simple ternary instead).
#include <cmath>
#include <limits>
#include "vector.hpp"
#include "hashmap.hpp" //for now until we implement our own hashmap
#include "queue.hpp"

// implemented our own pair struct so we can avoid stl
template<class U, class V>
struct Pair {
    U first;
    V second;
    Pair() : first(), second() {}
    Pair(const U& f, const V& s) : first(f), second(s) {}
};

struct Edge {
    int to;
    double weight;
};

template<class T1,class T2>
class BipartiteGraph{
    public:
        BipartiteGraph();
        void add_edge(T1 set1_item, T2 set2_item, double weight = 1.0);

        // [CHANGE] Generic node exclusion/inclusion API: lets callers temporarily remove
        // vertices from matching (Hopcroft-Karp & Hungarian) and restore them without deleting edges.
        bool exclude_node_set1(const T1& item);
        bool include_node_set1(const T1& item);
        bool exclude_node_set2(const T2& item);
        bool include_node_set2(const T2& item);
        bool is_node_set1_active(const T1& item) const;
        bool is_node_set2_active(const T2& item) const;
        void clear_exclusions();

        Vector<Pair<T1, T2>> get_max_cardinality_matching(); //returns result of Hopcroft-Karp
        Vector<Pair<T1,T2>> get_max_weight_matching(); //returns result of Hungarian algorithm
        // Commented out unimplemented declaration to match the commented-out body in bipartite.tpp (avoids linker error).
        // Vector<Pair<T1,T2>> get_max_weight_matching_jv(); //returns result of Jonker-Volgenant algorithm
        void debug_print(); // Testing the graph (Function made by AI)

    private:
        void add_node_set1(T1 item);
        void add_node_set2(T2 item);

        int num_set1; // Number of students for example
        int num_set2; // Number of internships for example
        enum { HK_INF = 1000000000 }; // "infinite" distance for Hopcroft-Karp layers
        HashMap<T1, int> set1_ids; // Name to ID
        HashMap<T2, int> set2_ids;
        Vector<T1> id_to_set1; // ID to Name (reverse map)
        Vector<T2> id_to_set2;

        Vector<Vector<Edge>> adj_list; //for Hopcroft-Karp
        Vector<int> match_set1,match_set2,dist;

        Vector<Vector<double>> cost_matrix; //for Hungarian algorithm

        // [CHANGE] Vertex active masks (true = participates in matching) and compact ID maps
        // used to build a smaller Hungarian cost matrix containing only active vertices.
        Vector<bool> active_set1;
        Vector<bool> active_set2;
        Vector<int> active_u_ids;
        Vector<int> active_v_ids;

        bool hk_bfs();
        bool hk_dfs(int set1_id);

        void prepare_hungarian_matrix();
        void solve_hungarian();
        // Commented out unimplemented declaration to match the commented-out body in bipartite.tpp.
        // void solve_jonker_volgenant();
        
};

#include "bipartite.tpp"   // function bodies
