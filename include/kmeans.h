#pragma once

#include <vector>
#include <random>
#include <algorithm>
#include <limits>
#include <cmath>
#include <iostream>

namespace kmeans {

template<typename T>
class KMeans {
private:
    int k_;
    int max_iterations_;
    std::vector<std::vector<T>> centroids_;
    std::vector<int> assignments_;
    
public:
    KMeans(int k, int max_iterations = 100) 
        : k_(k), max_iterations_(max_iterations) {}
    
    // Fit K-means to the data
    void fit(const std::vector<std::vector<T>>& data) {
        if (data.empty() || k_ <= 0) return;
        
        int dim = data[0].size();
        int n_samples = data.size();
        
        // Initialize centroids randomly
        initialize_centroids(data);
        
        assignments_.resize(n_samples);
        
        for (int iter = 0; iter < max_iterations_; ++iter) {
            bool converged = true;
            
            // Assign points to nearest centroid
            for (int i = 0; i < n_samples; ++i) {
                int nearest_centroid = find_nearest_centroid(data[i]);
                if (assignments_[i] != nearest_centroid) {
                    assignments_[i] = nearest_centroid;
                    converged = false;
                }
            }
            
            if (converged) {
                std::cout << "K-means converged after " << iter + 1 << " iterations" << std::endl;
                break;
            }
            
            // Update centroids
            update_centroids(data);
        }
    }
    
    // Get cluster assignments
    const std::vector<int>& get_assignments() const {
        return assignments_;
    }
    
    // Get centroids
    const std::vector<std::vector<T>>& get_centroids() const {
        return centroids_;
    }
    
    // Get points belonging to a specific cluster
    std::vector<std::vector<T>> get_cluster_points(const std::vector<std::vector<T>>& data, int cluster_id) const {
        std::vector<std::vector<T>> cluster_points;
        for (size_t i = 0; i < assignments_.size(); ++i) {
            if (assignments_[i] == cluster_id) {
                cluster_points.push_back(data[i]);
            }
        }
        return cluster_points;
    }
    
private:
    void initialize_centroids(const std::vector<std::vector<T>>& data) {
        int dim = data[0].size();
        int n_samples = data.size();
        
        centroids_.clear();
        centroids_.resize(k_);
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, n_samples - 1);
        
        // K-means++ initialization
        std::vector<bool> used(n_samples, false);
        
        // First centroid: random point
        int first_centroid = dis(gen);
        centroids_[0] = data[first_centroid];
        used[first_centroid] = true;
        
        // Subsequent centroids: choose with probability proportional to distance^2
        for (int i = 1; i < k_; ++i) {
            std::vector<T> distances(n_samples, std::numeric_limits<T>::max());
            
            for (int j = 0; j < n_samples; ++j) {
                if (used[j]) continue;
                
                for (int c = 0; c < i; ++c) {
                    T dist = euclidean_distance_squared(data[j], centroids_[c]);
                    distances[j] = std::min(distances[j], dist);
                }
            }
            
            // Choose next centroid with probability proportional to distance^2
            T total_distance = 0;
            for (int j = 0; j < n_samples; ++j) {
                if (!used[j]) total_distance += distances[j];
            }
            
            std::uniform_real_distribution<T> dis_real(0, total_distance);
            T random_value = dis_real(gen);
            
            T cumulative = 0;
            int selected = -1;
            for (int j = 0; j < n_samples; ++j) {
                if (used[j]) continue;
                cumulative += distances[j];
                if (cumulative >= random_value) {
                    selected = j;
                    break;
                }
            }
            
            if (selected == -1) selected = n_samples - 1;
            
            centroids_[i] = data[selected];
            used[selected] = true;
        }
    }
    
    int find_nearest_centroid(const std::vector<T>& point) const {
        T min_distance = std::numeric_limits<T>::max();
        int nearest = 0;
        
        for (int i = 0; i < k_; ++i) {
            T distance = euclidean_distance_squared(point, centroids_[i]);
            if (distance < min_distance) {
                min_distance = distance;
                nearest = i;
            }
        }
        
        return nearest;
    }
    
    void update_centroids(const std::vector<std::vector<T>>& data) {
        int dim = data[0].size();
        
        // Reset centroids
        for (auto& centroid : centroids_) {
            std::fill(centroid.begin(), centroid.end(), T(0));
        }
        
        std::vector<int> counts(k_, 0);
        
        // Sum all points in each cluster
        for (size_t i = 0; i < data.size(); ++i) {
            int cluster = assignments_[i];
            counts[cluster]++;
            
            for (int j = 0; j < dim; ++j) {
                centroids_[cluster][j] += data[i][j];
            }
        }
        
        // Average to get new centroids
        for (int i = 0; i < k_; ++i) {
            if (counts[i] > 0) {
                for (int j = 0; j < dim; ++j) {
                    centroids_[i][j] /= counts[i];
                }
            }
        }
    }
    
    T euclidean_distance_squared(const std::vector<T>& a, const std::vector<T>& b) const {
        T sum = 0;
        for (size_t i = 0; i < a.size(); ++i) {
            T diff = a[i] - b[i];
            sum += diff * diff;
        }
        return sum;
    }
};

} // namespace kmeans

