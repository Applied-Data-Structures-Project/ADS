// bipartite.tpp: the bodies of the functions declared in bipartite.hpp.
// Templates must be visible wherever they are used, so bipartite.hpp includes
// this file at its end instead of compiling it as a separate .cpp.
// Do not include this file directly; include "bipartite.hpp".

template<class T1,class T2>
BipartiteGraph<T1,T2>::BipartiteGraph(): num_set1(0), num_set2(0){}

template<class T1,class T2>
void BipartiteGraph<T1, T2>::add_node_set1(T1 item){
    set1_ids[item] = num_set1;
    // Use push_back (2x growth) instead of exact-size resize() to avoid O(N^2 + N*E) copying.
    id_to_set1.push_back(item);
    adj_list.push_back(Vector<Edge>());
    num_set1++;
    // [CHANGE] New Set 1 vertex starts active (included in matching).
    active_set1.push_back(true);
}

template<class T1,class T2>
void BipartiteGraph<T1, T2>::add_node_set2(T2 item){
    set2_ids[item] = num_set2;
    // Use push_back (2x growth) instead of exact-size resize() to avoid O(N^2) copying.
    id_to_set2.push_back(item);
    num_set2++;
    // [CHANGE] New Set 2 vertex starts active (included in matching).
    active_set2.push_back(true);
}

// [CHANGE] Generic node exclusion/inclusion helpers: toggle a vertex's active flag in O(1)
// average time without modifying adjacency lists or deleting edges.
template<class T1,class T2>
bool BipartiteGraph<T1, T2>::exclude_node_set1(const T1& item) {
    int* id = set1_ids.get(item);
    if (id == nullptr) return false;
    active_set1[*id] = false;
    return true;
}

template<class T1,class T2>
bool BipartiteGraph<T1, T2>::include_node_set1(const T1& item) {
    int* id = set1_ids.get(item);
    if (id == nullptr) return false;
    active_set1[*id] = true;
    return true;
}

template<class T1,class T2>
bool BipartiteGraph<T1, T2>::exclude_node_set2(const T2& item) {
    int* id = set2_ids.get(item);
    if (id == nullptr) return false;
    active_set2[*id] = false;
    return true;
}

template<class T1,class T2>
bool BipartiteGraph<T1, T2>::include_node_set2(const T2& item) {
    int* id = set2_ids.get(item);
    if (id == nullptr) return false;
    active_set2[*id] = true;
    return true;
}

template<class T1,class T2>
bool BipartiteGraph<T1, T2>::is_node_set1_active(const T1& item) const {
    const int* id = set1_ids.get(item);
    if (id == nullptr) return false;
    return active_set1[*id];
}

template<class T1,class T2>
bool BipartiteGraph<T1, T2>::is_node_set2_active(const T2& item) const {
    const int* id = set2_ids.get(item);
    if (id == nullptr) return false;
    return active_set2[*id];
}

template<class T1,class T2>
void BipartiteGraph<T1, T2>::clear_exclusions() {
    for (int i = 0; i < active_set1.size(); ++i) active_set1[i] = true;
    for (int j = 0; j < active_set2.size(); ++j) active_set2[j] = true;
}

template<class T1,class T2>
void BipartiteGraph<T1,T2>::add_edge(T1 set1_item, T2 set2_item, double weight){
    // Ignore NaN/Inf weights so they cannot poison costs or hang solve_hungarian().
    if (!std::isfinite(weight)) return;

    // Use get() instead of try/catch(out_of_range) for normal lookups (much faster, no exception spam).
    int* existing1 = set1_ids.get(set1_item);
    if (existing1 == nullptr) {
        add_node_set1(set1_item);
        existing1 = set1_ids.get(set1_item);
    }
    int set1_id = *existing1;

    int* existing2 = set2_ids.get(set2_item);
    if (existing2 == nullptr) {
        add_node_set2(set2_item);
        existing2 = set2_ids.get(set2_item);
    }
    int set2_id = *existing2;

    adj_list[set1_id].push_back({set2_id, weight});
}

template<class T1,class T2>
bool BipartiteGraph<T1,T2>::hk_bfs(){
    dist.assign(num_set1, HK_INF);

    // Using our custom Queue class instead of Vector + head index
    Queue<int> queue;

    // Every free set1 node starts at layer 0
    for (int u = 0; u < num_set1; ++u) {
        // [CHANGE] Skip excluded Set 1 vertices during Hopcroft-Karp BFS.
        if (active_set1[u] && match_set1[u] == -1) {
            dist[u] = 0;
            queue.push(u); // push into Queue
        }
    }

    int shortest = HK_INF; // layer of the first free set2 node we reach
    bool found = false;

    while (!queue.empty()) {
        int u = queue.front(); // get item at front of queue
        queue.pop();           // remove front item

        // Nodes deeper than the shortest augmenting path are useless
        if (dist[u] >= shortest) continue;

        for (int k = 0; k < (int)adj_list[u].size(); ++k) {
            int v = adj_list[u][k].to;
            // [CHANGE] Skip edges pointing to excluded Set 2 vertices.
            if (!active_set2[v]) continue;
            int w = match_set2[v]; // set1 node currently matched to v

            if (w == -1) {
                // v is free -> augmenting path ends here
                found = true;
                shortest = dist[u] + 1;
            } else if (dist[w] == HK_INF) {
                // first time reaching w: place it in the next layer
                dist[w] = dist[u] + 1;
                queue.push(w); // push into Queue
            }
        }
    }
    return found;
}

template<class T1,class T2>
bool BipartiteGraph<T1,T2>::hk_dfs(int set1_id){
    for (int k = 0; k < (int)adj_list[set1_id].size(); ++k) {
        int v = adj_list[set1_id][k].to;
        // [CHANGE] Skip edges pointing to excluded Set 2 vertices.
        if (!active_set2[v]) continue;
        int w = match_set2[v];

        // Case 1: v is free -> path ends here.
        // Case 2: v is matched to w in the next layer and w can be re-routed.
        if (w == -1 || (dist[w] == dist[set1_id] + 1 && hk_dfs(w))) {
            match_set1[set1_id] = v;
            match_set2[v] = set1_id;
            return true;
        }
    }

    // Dead end: remove this node from the layered graph for this phase
    dist[set1_id] = HK_INF;
    return false;
}

template<class T1,class T2>
Vector<Pair<T1,T2>> BipartiteGraph<T1,T2>::get_max_cardinality_matching() {
    Vector<Pair<T1, T2>> result;
    if (num_set1 == 0 || num_set2 == 0) return result;

    // Reset matching arrays
    match_set1.assign(num_set1, -1);
    match_set2.assign(num_set2, -1);

    // ==========================================
    // 1. GREEDY WARM-UP PHASE
    // ==========================================
    for (int u = 0; u < num_set1; ++u) {
        // [CHANGE] Ignore excluded Set 1 vertices in greedy warm-up.
        if (!active_set1[u]) continue;
        for (int k = 0; k < (int)adj_list[u].size(); ++k) {
            int v = adj_list[u][k].to;
            // [CHANGE] Ignore excluded Set 2 vertices in greedy warm-up.
            if (!active_set2[v]) continue;
            
            // If internship 'v' is free, pair student 'u' with 'v' immediately
            if (match_set2[v] == -1) {
                match_set1[u] = v;
                match_set2[v] = u;
                break; // Student 'u' is matched, stop checking their other edges
            }
        }
    }

    // ==========================================
    // 2. MAIN HOPCROFT-KARP LOOP
    // ==========================================
    // Runs BFS/DFS phases only for nodes that greedy missed or couldn't pair easily
    while (hk_bfs()) {
        for (int u = 0; u < num_set1; ++u) {
            // [CHANGE] Only start augmenting paths from active Set 1 vertices.
            if (active_set1[u] && match_set1[u] == -1) {
                hk_dfs(u);
            }
        }
    }

    // Post-processing: collect matched pairs
    for (int u = 0; u < num_set1; ++u) {
        // [CHANGE] Ensure only active vertex pairs are emitted.
        if (active_set1[u] && match_set1[u] != -1 && active_set2[match_set1[u]]) {
            result.push_back({id_to_set1[u], id_to_set2[match_set1[u]]});
        }
    }
    return result;
}

template<class T1,class T2>
void BipartiteGraph<T1, T2>::prepare_hungarian_matrix() {
    // [CHANGE] Compact only active Set 1 and Set 2 vertices into dense rows/cols
    // so excluded nodes are left out and solve_hungarian() runs on a smaller K x K matrix.
    active_u_ids = Vector<int>();
    active_v_ids = Vector<int>();
    for (int i = 0; i < num_set1; ++i) {
        if (active_set1[i]) active_u_ids.push_back(i);
    }
    Vector<int> compact_v(num_set2, -1);
    for (int j = 0; j < num_set2; ++j) {
        if (active_set2[j]) {
            compact_v[j] = active_v_ids.size();
            active_v_ids.push_back(j);
        }
    }

    if (active_u_ids.size() == 0 || active_v_ids.size() == 0) {
        cost_matrix = Vector<Vector<double>>();
        return;
    }

    // hungarian works on nxn matrix so we make dummy nodes to balance it
    // Replaced std::max with a simple ternary so <algorithm> is not needed.
    int K = (active_u_ids.size() > active_v_ids.size()) ? active_u_ids.size() : active_v_ids.size();

    // hungarian views lower weight as better so we invert cost
    double max_weight = 0.0;
    for (int row = 0; row < active_u_ids.size(); ++row) {
        int orig_u = active_u_ids[row];
        for (const Edge& edge : adj_list[orig_u]) {
            // Skip non-finite weights so max_weight stays finite.
            if (compact_v[edge.to] >= 0 && std::isfinite(edge.weight) && edge.weight > max_weight) {
                max_weight = edge.weight;
            }
        }
    }

    cost_matrix.assign(K, Vector<double>(K, max_weight));

    for (int row = 0; row < active_u_ids.size(); ++row) {
        int orig_u = active_u_ids[row];
        for (const Edge& edge : adj_list[orig_u]) {
            int col = compact_v[edge.to];
            // Only keep strictly positive finite edges so zero-weight/non-finite edges stay unmatchable.
            if (col < 0 || !std::isfinite(edge.weight) || edge.weight <= 0.0) continue;
            double inverted_cost = max_weight - edge.weight;
            if (!std::isfinite(inverted_cost)) continue;
            // if more than one edge connects same 2 nodes we only consider lowest cost
            if (inverted_cost < cost_matrix[row][col]) {
                cost_matrix[row][col] = inverted_cost;
            }
        }
    }
}

template<class T1,class T2>
void BipartiteGraph<T1, T2>::solve_hungarian() {
    int K = cost_matrix.size();
    if (K == 0) return;

    const double INF = std::numeric_limits<double>::infinity();

    // we use u and v to store how much delta weve subtracted from each column/row
    //so we dont have to update cost matrix
    // these start at 1 not 0 as 0 is dummy row and column
    Vector<double> u(K + 1, 0.0); //rows
    Vector<double> v(K + 1, 0.0); // columns
    Vector<int> p(K + 1, 0);   // this stores which row has claimed this column p[column] = row
    Vector<int> way(K + 1, 0); // helps us make the switch if 2 rows want the same column

    for (int i = 1; i <= K; ++i) {
        p[0] = i;
        int j0 = 0; // dummy column 0
        Vector<double> minv(K + 1, INF);
        Vector<bool> used(K + 1, false);

        do {
            used[j0] = true;
            int i0 = p[j0];
            double delta = INF;
            int j1 = 0;

            //loop through each column for this row and find min val so we can create a zero
            for (int j = 1; j <= K; ++j) {
                if (!used[j]) {
                    double cur = cost_matrix[i0 - 1][j - 1] - u[i0] - v[j];
                    if (cur < minv[j]) {
                        minv[j] = cur;
                        // this is new lowest cost for this column so we mark it
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
            }

            // Guard against NaN/Inf leaving j1 == 0, which would otherwise loop forever.
            if (j1 == 0) break;

            // create our 0s using the mins we calculated
            for (int j = 0; j <= K; ++j) {
                if (used[j]) {
                    u[p[j]] += delta;
                    // need to update both so 0s remain and dont go negative
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);

        // if a shift is required, follow all the second options
        // and shift them till everyone has 0
        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }

    // we store final matches (with dummy nodes)
    match_set1.assign(K, -1);
    match_set2.assign(K, -1);
    for (int j = 1; j <= K; ++j) {
        if (p[j] > 0) {
            match_set1[p[j] - 1] = j - 1;
            match_set2[j - 1] = p[j] - 1;
        }
    }
}

// this is a variant algorithm which is industry standard and gives way better average time complexity than hungarian
// but is a lot longer and more complicated, we can decide whether to keep or not later. Something like carpooling would probably
// need it as you'd run and update a lot. This implentation is from online.


// template<class T1,class T2>
// void BipartiteGraph<T1, T2>::solve_jonker_volgenant() {
//     int K = cost_matrix.size();
//     if (K == 0) return;

//     const double INF = std::numeric_limits<double>::infinity();
//     const double EPS = 1e-9;

//     Vector<double> v(K, 0.0);    // Column dual potentials
//     match_set1.assign(K, -1);    // Row to Col match
//     match_set2.assign(K, -1);    // Col to Row match
//     Vector<int> matches(K, 0);   // Count of rows assigned to each col
//     Vector<int> free_rows;       // Unassigned rows

//     // Phase 1: Column Reduction (find initial min in each column)
//     for (int j = K - 1; j >= 0; --j) {
//         double min_val = cost_matrix[0][j];
//         int i_min = 0;
//         for (int i = 1; i < K; ++i) {
//             if (cost_matrix[i][j] < min_val) {
//                 min_val = cost_matrix[i][j];
//                 i_min = i;
//             }
//         }
//         v[j] = min_val;
//         matches[i_min]++;
//         if (match_set1[i_min] == -1) {
//             match_set1[i_min] = j;
//             match_set2[j] = i_min;
//         } else if (v[j] < v[match_set1[i_min]]) {
//             match_set2[match_set1[i_min]] = -1;
//             match_set1[i_min] = j;
//             match_set2[j] = i_min;
//         }
//     }

//     // Phase 2: Reduction Transfer (adjust potentials for uniquely matched rows)
//     for (int i = 0; i < K; ++i) {
//         if (matches[i] == 0) {
//             free_rows.push_back(i);
//         } else if (matches[i] == 1) {
//             int j1 = match_set1[i];
//             double min_val = INF;
//             for (int j = 0; j < K; ++j) {
//                 if (j != j1) {
//                     double red_cost = cost_matrix[i][j] - v[j];
//                     if (red_cost < min_val) {
//                         min_val = red_cost;
//                     }
//                 }
//             }
//             v[j1] -= min_val;
//         }
//     }

//     // Phase 3: Augmenting Row Reduction (two rounds of greedy conflict resolution)
//     for (int loop = 0; loop < 2; ++loop) {
//         Vector<int> next_free;
//         for (int idx = 0; idx < (int)free_rows.size(); ++idx) {
//             int i = free_rows[idx];
//             double u1 = INF, u2 = INF;
//             int j1 = 0, j2 = -1;

//             // Find best (j1) and second-best (j2) columns for row i
//             for (int j = 0; j < K; ++j) {
//                 double h = cost_matrix[i][j] - v[j];
//                 if (h < u2) {
//                     if (h >= u1) {
//                         u2 = h;
//                         j2 = j;
//                     } else {
//                         u2 = u1;
//                         u1 = h;
//                         j2 = j1;
//                         j1 = j;
//                     }
//                 }
//             }

//             int i0 = match_set2[j1];
//             if (u1 < u2 - EPS) {
//                 v[j1] = v[j1] - (u2 - u1);
//             } else if (i0 != -1 && j2 != -1) {
//                 j1 = j2;
//                 i0 = match_set2[j1];
//             }

//             if (i0 != -1) {
//                 if (u1 < u2 - EPS) {
//                     // Re-evaluate displaced row immediately
//                     free_rows[idx] = i0;
//                     idx--;
//                 } else {
//                     next_free.push_back(i0);
//                 }
//             }
//             match_set1[i] = j1;
//             match_set2[j1] = i;
//         }
//         free_rows = next_free;
//     }

//     // Phase 4: Augmentation (Shortest Augmenting Path for remaining free rows)
//     Vector<double> d(K, INF);
//     Vector<int> pred(K, -1);
//     Vector<int> col_list(K);

//     for (int f = 0; f < (int)free_rows.size(); ++f) {
//         int free_row = free_rows[f];
//         for (int j = 0; j < K; ++j) {
//             d[j] = cost_matrix[free_row][j] - v[j];
//             pred[j] = free_row;
//             col_list[j] = j;
//         }

//         int low = 0, up = 0;
//         int unassigned_col = -1;
//         double min_d = 0.0;

//         // Dijkstra search with 3-way partitioned col_list (scanned, tight, remaining)
//         while (unassigned_col == -1) {
//             if ( up == low ) {
//                 min_d = d[col_list[up]];
//                 for (int k = up + 1; k < K; ++k) {
//                     int j = col_list[k];
//                     if (d[j] <= min_d) {
//                         if (d[j] < min_d) {
//                             up = low;
//                             min_d = d[j];
//                         }
//                         col_list[k] = col_list[up];
//                         col_list[up++] = j;
//                     }
//                 }
//                 for (int k = low; k < up; ++k) {
//                     if (match_set2[col_list[k]] == -1) {
//                         unassigned_col = col_list[k];
//                         break;
//                     }
//                 }
//             }

//             if (unassigned_col == -1) {
//                 int j1 = col_list[low++];
//                 int i = match_set2[j1];
//                 double u1 = cost_matrix[i][j1] - v[j1] - min_d;

//                 for (int k = up; k < K; ++k) {
//                     int j = col_list[k];
//                     double h = cost_matrix[i][j] - v[j] - u1;
//                     if (h < d[j]) {
//                         d[j] = h;
//                         pred[j] = i;
//                         if (std::abs(h - min_d) <= EPS) {
//                             if (match_set2[j] == -1) {
//                                 unassigned_col = j;
//                                 break;
//                             }
//                             col_list[k] = col_list[up];
//                             col_list[up++] = j;
//                         }
//                     }
//                 }
//             }
//         }

//         // Update column potentials for scanned columns
//         for (int k = 0; k < low; ++k) {
//             int j = col_list[k];
//             v[j] += d[j] - min_d;
//         }

//         // Augment matching along the shortest path
//         int j = unassigned_col;
//         int i = -1;
//         do {
//             i = pred[j];
//             match_set2[j] = i;
//             int next_j = match_set1[i];
//             match_set1[i] = j;
//             j = next_j;
//         } while (i != free_row);
//     }
// }

template<class T1,class T2>
Vector<Pair<T1, T2>> BipartiteGraph<T1, T2>::get_max_weight_matching() {
    Vector<Pair<T1, T2>> result;
    if (num_set1 == 0 || num_set2 == 0) return result;

    prepare_hungarian_matrix();
    // [CHANGE] If all vertices on either side were excluded, return an empty matching.
    if (active_u_ids.size() == 0 || active_v_ids.size() == 0) return result;
    solve_hungarian();

    // take the final matching to be only ones where you arent connected to dummy node
    // [CHANGE] Map compacted Hungarian row/col indices back to original active vertex IDs.
    for (int row = 0; row < active_u_ids.size(); ++row) {
        int matched_col = match_set1[row];
        if (matched_col >= 0 && matched_col < active_v_ids.size()) {
            int orig_u = active_u_ids[row];
            int orig_v = active_v_ids[matched_col];
            // if connection not in original then its dummy so disregard
            // Only strictly positive finite edges count as real matches (matches test_admin_minimums contract).
            bool valid_edge = false;
            for (const Edge& edge : adj_list[orig_u]) {
                if (edge.to == orig_v && std::isfinite(edge.weight) && edge.weight > 0.0) {
                    valid_edge = true;
                    break;
                }
            }
            if (valid_edge) {
                result.push_back({id_to_set1[orig_u], id_to_set2[orig_v]});
            }
        }
    }
    return result;
}

//exact same as other one just runs jv not hungarian if we plan to use it

// template<class T1,class T2>
// Vector<Pair<T1, T2>> BipartiteGraph<T1, T2>::get_max_weight_matching_jv() {
//     Vector<Pair<T1, T2>> result;
//     if (num_set1 == 0 || num_set2 == 0) return result;

//     prepare_hungarian_matrix();
//     solve_jonker_volgenant();

//     for (int i = 0; i < num_set1; ++i) {
//         int matched_j = match_set1[i];
//         if (matched_j >= 0 && matched_j < num_set2) {
//             bool valid_edge = false;
//             for (const Edge& edge : adj_list[i]) {
//                 if (edge.to == matched_j && edge.weight > 0.0) {
//                     valid_edge = true;
//                     break;
//                 }
//             }
//             if (valid_edge) {
//                 result.push_back({id_to_set1[i], id_to_set2[matched_j]});
//             }
//         }
//     }
//     return result;
// }

template<class T1,class T2>
void BipartiteGraph<T1, T2>::debug_print() {
    std::cout << "=== GRAPH DEBUG INFO ===\n\n";

    std::cout << "--- SET 1 (Students) [" << num_set1 << "] ---\n";
    for (int i = 0; i < num_set1; ++i) {
        std::cout << "  ID " << i << ": " << id_to_set1[i] << "\n";
    }

    std::cout << "\n--- SET 2 (Internships) [" << num_set2 << "] ---\n";
    for (int i = 0; i < num_set2; ++i) {
        std::cout << "  ID " << i << ": " << id_to_set2[i] << "\n";
    }

    std::cout << "\n--- ADJACENCY LIST (Unweighted / HK) ---\n";
    for (int i = 0; i < num_set1; ++i) {
        std::cout << "  " << id_to_set1[i] << " -> ";
        for (const auto& edge : adj_list[i]) {
            std::cout << id_to_set2[edge.to] << " (weight: " << edge.weight << ") ";
        }
        std::cout << "\n";
    }

    std::cout << "========================\n";
}
