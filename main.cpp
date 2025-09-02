#include "include/hnswlib.h"
#include "include/space_l2.h"
#include "include/sift_utils.h"
#include "include/aggregator.h"  // Your aggregator module
#include <iostream>
#include <vector>
#include <chrono>
#include <random>
#include <algorithm>
#include <fstream>

// Simulate multiple workers by loading split indexes
std::vector<WorkerResult> simulateWorkerQueries(
    const std::vector<hnswlib::HierarchicalNSW<float>*>& worker_indexes,
    const std::vector<float>& query_vector,
    int k_per_worker) {
    
    std::vector<WorkerResult> worker_results;
    
    for (size_t worker_id = 0; worker_id < worker_indexes.size(); ++worker_id) {
        WorkerResult worker_result;
        
        // Query this worker's index
        auto search_result = worker_indexes[worker_id]->searchKnn(query_vector.data(), k_per_worker);
        
        // Convert priority queue to vector
        while (!search_result.empty()) {
            auto pair = search_result.top();
            search_result.pop();
            
            Neighbor neighbor;
            neighbor.id = pair.second;
            neighbor.distance = pair.first;
            worker_result.results.push_back(neighbor);
        }
        
        // Reverse to get ascending order (closest first)
        std::reverse(worker_result.results.begin(), worker_result.results.end());
        
        worker_results.push_back(worker_result);
        
        std::cout << "Worker " << worker_id << " returned " << worker_result.results.size() 
                  << " results (k=" << k_per_worker << ")" << std::endl;
    }
    
    return worker_results;
}

int main() {
    
    // Check if data exists
    std::ifstream data_check("../data/sift/sift_base.fvecs");
    if (!data_check.good()) {
        std::cout << "SIFT1M dataset not found in data/sift/ directory!" << std::endl;
        return 1;
    }
    data_check.close();
    
    // Load SIFT1M dataset (limit to first 100K vectors for faster processing)
    std::cout << "\n1. Loading SIFT1M dataset..." << std::endl;
    auto start_time = std::chrono::high_resolution_clock::now();
    
    std::vector<std::vector<float>> sift_data = sift_utils::read_fvecs<float>("../data/sift/sift_base.fvecs", 100000);
    
    auto load_time = std::chrono::high_resolution_clock::now();
    auto load_duration = std::chrono::duration_cast<std::chrono::milliseconds>(load_time - start_time);
    std::cout << "Loaded " << sift_data.size() << " vectors in " << load_duration.count() << " ms" << std::endl;
    
    if (sift_data.empty()) {
        std::cerr << "Failed to load SIFT data!" << std::endl;
        return 1;
    }
    
    int dim = sift_data[0].size();
    
    // Simulate multiple workers by creating 4 smaller indexes
    std::cout << "\n2. Building multiple worker indexes (simulating shards)..." << std::endl;
    
    int num_workers = 4;
    int points_per_worker = sift_data.size() / num_workers;
    std::vector<hnswlib::HierarchicalNSW<float>*> worker_indexes;
    
    // HNSW parameters
    int M = 16;
    int ef_construction = 200;
    int ef_search = 100;
    
    for (int worker_id = 0; worker_id < num_workers; ++worker_id) {
        std::cout << "Building index for worker " << worker_id << "..." << std::endl;
        
        hnswlib::L2Space* space = new hnswlib::L2Space(dim);
        hnswlib::HierarchicalNSW<float>* worker_index = new hnswlib::HierarchicalNSW<float>(
            space, points_per_worker, M, ef_construction);
        
        // Add points for this worker
        int start_idx = worker_id * points_per_worker;
        int end_idx = std::min(start_idx + points_per_worker, (int)sift_data.size());
        
        for (int i = start_idx; i < end_idx; ++i) {
            worker_index->addPoint(sift_data[i].data(), i);
        }
        
        worker_index->setEf(ef_search);
        worker_indexes.push_back(worker_index);
        
        std::cout << "Worker " << worker_id << " index built with " 
                  << (end_idx - start_idx) << " points" << std::endl;
    }
    
    auto build_time = std::chrono::high_resolution_clock::now();
    auto build_duration = std::chrono::duration_cast<std::chrono::milliseconds>(build_time - start_time);
    std::cout << "All worker indexes built in " << build_duration.count() << " ms" << std::endl;
    
    // Test aggregator with multiple queries
    std::cout << "\n3. Testing Aggregator module..." << std::endl;
    
    Aggregator aggregator;
    int k_global = 10;  // Want top-10 global results
    int k_per_worker = 15;  // Each worker returns top-15 local results
    int num_test_queries = 5;
    
    // Use some vectors as queries (not in any worker index for realistic test)
    std::vector<std::vector<float>> query_vectors;
    for (int i = 0; i < num_test_queries; ++i) {
        // Use vectors from end of dataset as queries
        int query_idx = sift_data.size() - 1 - i;
        query_vectors.push_back(sift_data[query_idx]);
    }
    
    for (int query_id = 0; query_id < num_test_queries; ++query_id) {
        std::cout << "\n--- Query " << query_id + 1 << " ---" << std::endl;
        
        start_time = std::chrono::high_resolution_clock::now();
        
        // 1. Simulate distributed query: each worker returns local top-k
        std::vector<WorkerResult> worker_results = simulateWorkerQueries(
            worker_indexes, query_vectors[query_id], k_per_worker);
        
        // 2. Aggregate results
        AggregatedResult final_result = aggregator.aggregate(worker_results, k_global);
        
        auto query_time = std::chrono::high_resolution_clock::now();
        auto query_duration = std::chrono::duration_cast<std::chrono::microseconds>(query_time - start_time);
        
        // 3. Display results
        std::cout << "Aggregated top-" << k_global << " results:" << std::endl;
        for (size_t i = 0; i < final_result.topk.size(); ++i) {
            std::cout << "  " << (i+1) << ". ID: " << final_result.topk[i] << std::endl;
        }
        
        std::cout << "Query processed in " << query_duration.count() << " μs" << std::endl;
        
        // 4. Verify no duplicates
        std::vector<int> sorted_ids = final_result.topk;
        std::sort(sorted_ids.begin(), sorted_ids.end());
        bool has_duplicates = std::adjacent_find(sorted_ids.begin(), sorted_ids.end()) != sorted_ids.end();
        std::cout << "Has duplicates: " << (has_duplicates ? "YES" : "NO") << std::endl;
    }
    
    // Benchmark aggregator performance
    std::cout << "\n4. Benchmarking Aggregator performance..." << std::endl;
    
    int num_benchmark_queries = 100;
    auto benchmark_start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_benchmark_queries; ++i) {
        // Use random query vector
        std::vector<float> random_query = query_vectors[i % query_vectors.size()];
        
        // Get worker results
        std::vector<WorkerResult> worker_results = simulateWorkerQueries(
            worker_indexes, random_query, k_per_worker);
        
        // Aggregate
        AggregatedResult result = aggregator.aggregate(worker_results, k_global);
    }
    
    auto benchmark_end = std::chrono::high_resolution_clock::now();
    auto benchmark_duration = std::chrono::duration_cast<std::chrono::microseconds>(benchmark_end - benchmark_start);
    
    std::cout << "Processed " << num_benchmark_queries << " queries in " 
              << benchmark_duration.count() << " μs" << std::endl;
    std::cout << "Average aggregation time: " 
              << (benchmark_duration.count() / num_benchmark_queries) << " μs per query" << std::endl;
    
    // Cleanup
    for (auto* index : worker_indexes) {
        delete index;
    }
    
    std::cout << "\n=== Aggregator testing completed successfully! ===" << std::endl;
    
    return 0;
}