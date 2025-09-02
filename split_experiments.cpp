// // Minimal experiment: vary original index size; compare KMeans-rebuild vs HNSW splitter.
// #include "include/hnswlib.h"
// #include "include/space_l2.h"
// #include "include/sift_utils.h"
// #include "include/kmeans.h"
// #include "include/hnsw_splitter.h"
// #include <iostream>
// #include <vector>
// #include <chrono>
// #include <fstream>
// #include <memory>
// #include <algorithm>
// #include <limits>

// struct Row {
//     size_t n;
//     double split_ms;
//     double rebuild_ms;
// };

// static std::unique_ptr<hnswlib::HierarchicalNSW<float>> buildIndexWithLabels(
//     const std::vector<std::vector<float>> &data,
//     const std::vector<hnswlib::labeltype> &labels,
//     int M = 16,
//     int ef_construction = 200) {
//     int dim = (int)data[0].size();
//     hnswlib::L2Space *space = new hnswlib::L2Space(dim);
//     auto index = std::make_unique<hnswlib::HierarchicalNSW<float>>(space, (size_t)data.size(), M, ef_construction);
//     for (size_t i = 0; i < data.size(); ++i) index->addPoint(data[i].data(), labels[i]);
//     return index;
// }

// static std::unique_ptr<hnswlib::HierarchicalNSW<float>> rebuildOnCluster(
//     const std::vector<std::vector<float>> &data,
//     const std::vector<int> &assign, int cid) {
//     std::vector<std::vector<float>> subset;
//     std::vector<hnswlib::labeltype> labels;
//     subset.reserve(data.size());
//     labels.reserve(data.size());
//     for (size_t i = 0; i < data.size(); ++i) if (assign[i] == cid) { subset.push_back(data[i]); labels.push_back((hnswlib::labeltype)i); }
//     if (subset.empty()) throw std::runtime_error("empty cluster");
//     return buildIndexWithLabels(subset, labels);
// }

// static int findNearestCentroid(const std::vector<float> &vec, const std::vector<std::vector<float>> &centroids);


// static double recallAt1(hnswlib::HierarchicalNSW<float> *idx0,
//                         hnswlib::HierarchicalNSW<float> *idx1,
//                         const std::vector<std::vector<float>> &queries,
//                         const std::vector<std::vector<int>> &gt,
//                         const std::vector<std::vector<float>> &centroids) {
//     size_t Q = queries.size();
//     size_t hits = 0;
//     idx0->setEf(200); idx1->setEf(200);
    
//     for (size_t i = 0; i < Q; ++i) {
//         int cid = findNearestCentroid(queries[i], centroids);
//         auto *idx = (cid == 0 ? idx0 : idx1);
        
//         // Search in the assigned cluster
//         auto res = idx->searchKnn(queries[i].data(), 1);
//         if (!res.empty()) {
//             hnswlib::labeltype lab = res.top().second;
//             if (!gt[i].empty() && lab == gt[i][0]) {
//                 hits++;
//             }
//         }
//     }
//     return (double)hits / (double)Q;
// }

// static double recallAt10(hnswlib::HierarchicalNSW<float> *idx0,
//                          hnswlib::HierarchicalNSW<float> *idx1,
//                          const std::vector<std::vector<float>> &queries,
//                          const std::vector<std::vector<int>> &gt,
//                          const std::vector<std::vector<float>> &centroids) {
//     size_t Q = queries.size();
//     size_t hits = 0;
//     idx0->setEf(200); idx1->setEf(200);
    
//     for (size_t i = 0; i < Q; ++i) {
//         int cid = findNearestCentroid(queries[i], centroids);
//         auto *idx = (cid == 0 ? idx0 : idx1);
        
//         std::vector<hnswlib::labeltype> all_results;
        
//         // Search in assigned cluster
//         auto res = idx->searchKnn(queries[i].data(), 10);
//         while (!res.empty()) { 
//             all_results.push_back(res.top().second); 
//             res.pop(); 
//         }
        
//         // Check if any ground truth is found
//         bool found = false;
//         for (auto g : gt[i]) {
//             for (auto r : all_results) {
//                 if ((int)r == g) { 
//                     found = true; 
//                     break; 
//                 }
//             }
//             if (found) break;
//         }
//         if (found) hits++;
//     }
//     return (double)hits / (double)Q;
// }

// int run_million_recall() {
//     std::cout << "=== Starting 1M Recall Experiment ===" << std::endl;

//     // Check if 1M index already exists
//     std::string index_file = "million_index.bin";
//     std::unique_ptr<hnswlib::HierarchicalNSW<float>> original;
//     std::unique_ptr<hnswlib::L2Space> space;  // Keep space in scope
//     int dim = 128;
    
//     if (std::ifstream(index_file)) {
//         std::cout << "Loading existing 1M index from " << index_file << "..." << std::endl;
//         space = std::make_unique<hnswlib::L2Space>(dim);
//         original = std::make_unique<hnswlib::HierarchicalNSW<float>>(space.get(), index_file);
//         std::cout << "Loaded index with " << original->getCurrentElementCount() << " points" << std::endl;
//     } else {
//         // Load datasets
//         std::cout << "Loading SIFT datasets..." << std::endl;
//         auto base = sift_utils::read_fvecs<float>("data/sift/sift_base.fvecs", 1000000);
//         std::cout << "Loaded " << base.size() << " base vectors" << std::endl;
//         auto learn = sift_utils::read_fvecs<float>("data/sift/sift_learn.fvecs", -1);
//         std::cout << "Loaded " << learn.size() << " learn vectors" << std::endl;
//         auto queries = sift_utils::read_fvecs<float>("data/sift/sift_query.fvecs", -1);
//         std::cout << "Loaded " << queries.size() << " query vectors" << std::endl;
//         auto gt = sift_utils::read_ivecs("data/sift/sift_groundtruth.ivecs", -1);
//         std::cout << "Loaded " << gt.size() << " ground truth vectors" << std::endl;

//         dim = (int)base[0].size();
//         std::cout << "Vector dimension: " << dim << std::endl;

//         // Build original index over 1M
//         std::cout << "\nBuilding original HNSW index on " << base.size() << " vectors..." << std::endl;
//         space = std::make_unique<hnswlib::L2Space>(dim);
//         original = std::make_unique<hnswlib::HierarchicalNSW<float>>(space.get(), base.size(), 16, 200);
//         for (size_t i = 0; i < base.size(); ++i) original->addPoint(base[i].data(), (hnswlib::labeltype)i);
//         std::cout << "Original index built successfully" << std::endl;
        
//         // Save the index
//         std::cout << "Saving index to " << index_file << "..." << std::endl;
//         original->saveIndex(index_file);
//         std::cout << "Index saved successfully" << std::endl;
//     }

//     // Simple test to verify the index is working
//     std::cout << "\nVerifying index is working..." << std::endl;
//     try {
//         // Create a simple test vector
//         std::vector<float> test_vec(dim, 0.0f);
//         auto test_res = original->searchKnn(test_vec.data(), 1);
//         std::cout << "Index test successful, found " << test_res.size() << " results" << std::endl;
//     } catch (const std::exception& e) {
//         std::cout << "Index test failed: " << e.what() << std::endl;
//         return 1;
//     }

//     // Load datasets for evaluation
//     std::cout << "Loading datasets for evaluation..." << std::endl;
//     auto queries = sift_utils::read_fvecs<float>("data/sift/sift_query.fvecs", -1);
//     std::cout << "Loaded " << queries.size() << " query vectors" << std::endl;
//     auto gt = sift_utils::read_ivecs("data/sift/sift_groundtruth.ivecs", -1);
//     std::cout << "Loaded " << gt.size() << " ground truth vectors" << std::endl;

//     // Load base data for clustering
//     auto base = sift_utils::read_fvecs<float>("data/sift/sift_base.fvecs", 1000000);
//     std::cout << "Loaded " << base.size() << " base vectors for clustering" << std::endl;

//     // Test: Search for the first base vector (should definitely be in the index)
//     std::cout << "Testing search for first base vector..." << std::endl;
//     try {
//         auto base_res = original->searchKnn(base[0].data(), 1);
//         if (!base_res.empty()) {
//             std::cout << "  Found first base vector with label: " << base_res.top().second << std::endl;
//             std::cout << "  Expected label: 0" << std::endl;
//             std::cout << "  Distance: " << base_res.top().first << std::endl;
//         } else {
//             std::cout << "  WARNING: Could not find first base vector in index!" << std::endl;
//         }
//     } catch (const std::exception& e) {
//         std::cout << "  Error searching for first base vector: " << e.what() << std::endl;
//     }
    
//     // Fit KMeans on entire base dataset (k=2)
//     std::cout << "\nRunning K-means clustering on entire base dataset (k=2)..." << std::endl;
//     kmeans::KMeans<float> km(2, 50);
//     km.fit(base);
//     const auto &centroids = km.get_centroids();
//     std::cout << "K-means completed. Centroids computed." << std::endl;
    
//     // Get cluster assignments directly from k-means
//     const auto &assign = km.get_assignments();
    
//     // Count cluster sizes
//     int cluster0_size = 0, cluster1_size = 0;
//     for (int a : assign) {
//         if (a == 0) cluster0_size++;
//         else cluster1_size++;
//     }
//     std::cout << "Cluster 0: " << cluster0_size << " points, Cluster 1: " << cluster1_size << " points" << std::endl;

//     // Test original index recall for comparison
//     std::cout << "\nTesting original index recall for comparison..." << std::endl;
//     original->setEf(200);
    
//     std::cout << "Testing original index with first few queries..." << std::endl;
//     for (size_t i = 0; i < std::min(queries.size(), (size_t)5); ++i) {
//         try {
//             auto res = original->searchKnn(queries[i].data(), 1);
//             std::cout << "Query " << i << " successful, found " << res.size() << " results" << std::endl;
//             if (!res.empty()) {
//                 std::cout << "  Top result: label=" << res.top().second << ", gt=" << gt[i][0] << std::endl;
//                 std::cout << "  Distance: " << res.top().first << std::endl;
//             }
//         } catch (const std::exception& e) {
//             std::cout << "Query " << i << " failed: " << e.what() << std::endl;
//             return 1;
//         }
//     }
    
//     // Debug: Check what the ground truth looks like
//     std::cout << "\nDebug: First 5 ground truth entries:" << std::endl;
//     for (size_t i = 0; i < std::min(queries.size(), (size_t)5); ++i) {
//         std::cout << "Query " << i << " GT: [";
//         for (size_t j = 0; j < std::min(gt[i].size(), (size_t)5); ++j) {
//             std::cout << gt[i][j];
//             if (j + 1 < std::min(gt[i].size(), (size_t)5)) std::cout << ", ";
//         }
//         std::cout << "]" << std::endl;
//     }
    
//     int orig_hits_1 = 0, orig_hits_10 = 0;
//     for (size_t i = 0; i < queries.size(); ++i) {
//         try {
//             auto res = original->searchKnn(queries[i].data(), 1);
//             if (!res.empty() && res.top().second == gt[i][0]) orig_hits_1++;
            
//             res = original->searchKnn(queries[i].data(), 10);
//             std::vector<hnswlib::labeltype> got;
//             while (!res.empty()) { got.push_back(res.top().second); res.pop(); }
//             bool found = false;
//             for (auto g : gt[i]) {
//                 for (auto r : got) if (r == g) { found = true; break; }
//                 if (found) break;
//             }
//             if (found) orig_hits_10++;
//         } catch (const std::exception& e) {
//             std::cout << "Error on query " << i << ": " << e.what() << std::endl;
//             return 1;
//         }
//     }
//     double orig_r1 = (double)orig_hits_1 / queries.size();
//     double orig_r10 = (double)orig_hits_10 / queries.size();
//     std::cout << "Original index: R@1=" << orig_r1 << ", R@10=" << orig_r10 << std::endl;
//     std::cout << "  Hits@1: " << orig_hits_1 << "/" << queries.size() << std::endl;
//     std::cout << "  Hits@10: " << orig_hits_10 << "/" << queries.size() << std::endl;

//     // Split method
//     std::cout << "\nTesting HNSW Splitter method..." << std::endl;
//     hnswlib::L2Space spaceA(dim), spaceB(dim);
//     hnsw_splitter::HNSWSplitter<float> splitter(original.get(), &spaceA, &spaceB, dim);
//     std::cout << "Splitting index by edge cutting..." << std::endl;
    
//     std::pair<std::unique_ptr<hnswlib::HierarchicalNSW<float>>, std::unique_ptr<hnswlib::HierarchicalNSW<float>>> split_pair;
//     try {
//         split_pair = splitter.splitIndexByEdgeCutting(assign);
//         std::cout << "Split completed. Index 0: " << split_pair.first->getCurrentElementCount() 
//                   << " points, Index 1: " << split_pair.second->getCurrentElementCount() << " points" << std::endl;
        
//         // Test the split indexes with a few queries
//         std::cout << "Testing split indexes with first few queries..." << std::endl;
//         for (size_t i = 0; i < std::min(queries.size(), (size_t)3); ++i) {
//             int cid = findNearestCentroid(queries[i], centroids);
//             auto *idx = (cid == 0 ? split_pair.first.get() : split_pair.second.get());
//             try {
//                 auto res = idx->searchKnn(queries[i].data(), 1);
//                 std::cout << "Split query " << i << " (cluster " << cid << ") successful, found " << res.size() << " results" << std::endl;
//             } catch (const std::exception& e) {
//                 std::cout << "Split query " << i << " failed: " << e.what() << std::endl;
//                 return 1;
//             }
//         }
//     } catch (const std::exception& e) {
//         std::cout << "Split failed: " << e.what() << std::endl;
//         return 1;
//     }

//     // Rebuild method
//     std::cout << "\nTesting Rebuild method..." << std::endl;
//     std::cout << "Rebuilding cluster 0..." << std::endl;
//     auto rebuildA = rebuildOnCluster(base, assign, 0);
//     std::cout << "Rebuilding cluster 1..." << std::endl;
//     auto rebuildB = rebuildOnCluster(base, assign, 1);
//     std::cout << "Rebuild completed. Index 0: " << rebuildA->getCurrentElementCount() 
//               << " points, Index 1: " << rebuildB->getCurrentElementCount() << " points" << std::endl;

//     // Compute recall (route queries by centroids)
//     std::cout << "\nComputing recall metrics..." << std::endl;
//     std::cout << "Testing Split method..." << std::endl;
//     double split_r1 = recallAt1(split_pair.first.get(), split_pair.second.get(), queries, gt, centroids);
//     std::cout << "Split Recall@1: " << split_r1 << std::endl;
//     double split_r10 = recallAt10(split_pair.first.get(), split_pair.second.get(), queries, gt, centroids);
//     std::cout << "Split Recall@10: " << split_r10 << std::endl;
    
//     std::cout << "Testing Rebuild method..." << std::endl;
//     double rebuild_r1 = recallAt1(rebuildA.get(), rebuildB.get(), queries, gt, centroids);
//     std::cout << "Rebuild Recall@1: " << rebuild_r1 << std::endl;
//     double rebuild_r10 = recallAt10(rebuildA.get(), rebuildB.get(), queries, gt, centroids);
//     std::cout << "Rebuild Recall@10: " << rebuild_r10 << std::endl;

//     std::cout << "\nSaving results to million_recall.csv..." << std::endl;
//     std::ofstream out("million_recall.csv");
//     out << "Method,Recall@1,Recall@10\n";
//     out << "Original," << orig_r1 << "," << orig_r10 << "\n";
//     out << "Split," << split_r1 << "," << split_r10 << "\n";
//     out << "Rebuild," << rebuild_r1 << "," << rebuild_r10 << "\n";
//     out.close();

//     std::cout << "\n=== 1M Recall Experiment Complete ===" << std::endl;
//     std::cout << "Results saved to million_recall.csv" << std::endl;
//     std::cout << "Summary:" << std::endl;
//     std::cout << "  Original: R@1=" << orig_r1 << ", R@10=" << orig_r10 << std::endl;
//     std::cout << "  Split:   R@1=" << split_r1 << ", R@10=" << split_r10 << std::endl;
//     std::cout << "  Rebuild: R@1=" << rebuild_r1 << ", R@10=" << rebuild_r10 << std::endl;
//     return 0;
// }

// // ================= Additional 1M recall experiment =================
// static int findNearestCentroid(const std::vector<float> &vec, const std::vector<std::vector<float>> &centroids) {
//     int best = 0;
//     float bestDist = std::numeric_limits<float>::max();
//     for (int c = 0; c < (int)centroids.size(); ++c) {
//         float d = 0.0f;
//         for (size_t j = 0; j < vec.size(); ++j) {
//             float diff = vec[j] - centroids[c][j];
//             d += diff * diff;
//         }
//         if (d < bestDist) { bestDist = d; best = c; }
//     }
//     return best;
// }



// int main(int argc, char** argv) {
//     if (argc > 1 && std::string(argv[1]) == "--run-million") {
//         return run_million_recall();
//     }
//     std::ifstream f("data/sift/sift_base.fvecs");
//     if (!f.good()) {
//         std::cout << "SIFT1M dataset not found in data/sift/." << std::endl;
//         return 1;
//     }
//     f.close();

//     std::vector<size_t> sizes = {10000, 25000, 50000, 75000, 100000};
//     std::ofstream csv("benchmark_results.csv");
//     csv << "N,SplitMs,RebuildMs\n";

//     for (size_t n : sizes) {
//         std::cout << "\n--- N=" << n << " ---" << std::endl;
//         auto data = sift_utils::read_fvecs<float>("data/sift/sift_base.fvecs", (int)n);
//         if (data.empty()) { std::cout << "no data" << std::endl; continue; }
//         int dim = (int)data[0].size();

//         // Build original index
//         hnswlib::L2Space space(dim);
//         auto original = std::make_unique<hnswlib::HierarchicalNSW<float>>(&space, n, 16, 200);
//         for (size_t i = 0; i < n; ++i) original->addPoint(data[i].data(), (hnswlib::labeltype)i);

//         // KMeans for 2 clusters
//         kmeans::KMeans<float> km(2, 50);
//         km.fit(data);
//         const auto &assign = km.get_assignments();

//         // Rebuild timing
//         auto t0 = std::chrono::high_resolution_clock::now();
//         auto r1 = rebuildOnCluster(data, assign, 0);
//         auto r2 = rebuildOnCluster(data, assign, 1);
//         auto t1 = std::chrono::high_resolution_clock::now();
//         double rebuild_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

//         // Split timing
//         hnswlib::L2Space spaceA(dim), spaceB(dim);
//         hnsw_splitter::HNSWSplitter<float> splitter(original.get(), &spaceA, &spaceB, dim);
//         t0 = std::chrono::high_resolution_clock::now();
//         auto pairIdx = splitter.splitIndexByEdgeCutting(assign);
//         t1 = std::chrono::high_resolution_clock::now();
//         double split_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

//         csv << n << "," << split_ms << "," << rebuild_ms << "\n";
//         std::cout << "Split: " << split_ms << " ms, Rebuild: " << rebuild_ms << " ms" << std::endl;
//     }

//     csv.close();
//     std::cout << "\nSaved to benchmark_results.csv" << std::endl;
//     return 0;
// }



