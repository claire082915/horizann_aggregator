#pragma once

#include <vector>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace sift_utils {

template<typename T>
std::vector<std::vector<T>> read_fvecs(const std::string& filename, int max_vectors = -1) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) throw std::runtime_error("Cannot open file: " + filename);

    std::vector<std::vector<T>> vectors;
    int count = 0;

    while (file.good() && (max_vectors == -1 || count < max_vectors)) {
        int dim;
        file.read(reinterpret_cast<char*>(&dim), sizeof(int));
        if (!file) break;

        std::vector<T> vec(dim);
        file.read(reinterpret_cast<char*>(vec.data()), dim * sizeof(T));
        if (!file) break;

        vectors.push_back(std::move(vec));
        count++;
    }

    file.close();
    std::cout << "Read " << vectors.size() << " vectors from " << filename << std::endl;
    return vectors;
}

std::vector<std::vector<int>> read_ivecs(const std::string& filename, int max_vectors = -1) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) throw std::runtime_error("Cannot open file: " + filename);

    std::vector<std::vector<int>> vectors;
    int count = 0;

    while (file.good() && (max_vectors == -1 || count < max_vectors)) {
        int num;
        file.read(reinterpret_cast<char*>(&num), sizeof(int));
        if (!file) break;

        std::vector<int> vec(num);
        file.read(reinterpret_cast<char*>(vec.data()), num * sizeof(int));
        if (!file) break;

        vectors.push_back(std::move(vec));
        count++;
    }

    file.close();
    std::cout << "Read " << vectors.size() << " vectors from " << filename << std::endl;
    return vectors;
}

} // namespace sift_utils
