#include <vector>
#include <algorithm>
#include <unordered_map>

struct Neighbor {
    int id;          // vector or point ID
    float distance;  // distance from query
};

struct WorkerResult {
    std::vector<Neighbor> results;  // local top-k results
};

struct AggregatedResult {
    std::vector<int> topk;  // final merged and sorted results
};

class Aggregator {
public:
    AggregatedResult aggregate(const std::vector<WorkerResult>& worker_results, int k) {
        // Map to store best distance for each ID
        std::unordered_map<int, float> best_distances;
        
        // Collect all results and keep only the best distance for each ID
        for (const auto& worker_result : worker_results) {
            for (const auto& neighbor : worker_result.results) {
                auto it = best_distances.find(neighbor.id);
                if (it == best_distances.end() || neighbor.distance < it->second) {
                    best_distances[neighbor.id] = neighbor.distance;
                }
            }
        }
        
        // Convert map to vector of Neighbors for sorting
        std::vector<Neighbor> all_candidates;
        all_candidates.reserve(best_distances.size());
        
        for (const auto& pair : best_distances) {
            all_candidates.push_back({pair.first, pair.second});
        }
        
        // Sort by distance (ascending - smaller distance = closer)
        std::sort(all_candidates.begin(), all_candidates.end(), 
                  [](const Neighbor& a, const Neighbor& b) {
                      return a.distance < b.distance;
                  });
        
        // Extract top-k IDs
        AggregatedResult result;
        result.topk.reserve(k);
        
        int num_results = std::min(k, static_cast<int>(all_candidates.size()));
        for (int i = 0; i < num_results; ++i) {
            result.topk.push_back(all_candidates[i].id);
        }
        
        return result;
    }
};