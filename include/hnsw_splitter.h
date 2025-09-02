// #pragma once

// #include "hnswalg.h"
// #include <vector>
// #include <memory>
// #include <cstring>
// #include <algorithm>
// #include <stdexcept>

// namespace hnsw_splitter {

// template <typename dist_t>
// class HNSWSplitter {
// public:
//     explicit HNSWSplitter(hnswlib::HierarchicalNSW<dist_t>* original, hnswlib::SpaceInterface<dist_t> *spaceA, hnswlib::SpaceInterface<dist_t> *spaceB, int dim)
//         : orig_(original), spaceA_(spaceA), spaceB_(spaceB), dim_(dim) {}

//     // Returns two brand-new indexes owning their memory.
//     std::pair<std::unique_ptr<hnswlib::HierarchicalNSW<dist_t>>, std::unique_ptr<hnswlib::HierarchicalNSW<dist_t>>>
//     splitIndexByEdgeCutting(const std::vector<int>& cluster_assignments) {

//         using tableint       = hnswlib::tableint;
//         using linklistsizeint= hnswlib::linklistsizeint;

//         const size_t N = orig_->getCurrentElementCount();
//         if (cluster_assignments.size() != N)
//             throw std::runtime_error("cluster_assignments size != index size");

//         // Build mapping: oldId -> newId in A/B
//         std::vector<tableint> mapA(N, (tableint)-1), mapB(N, (tableint)-1);
//         {
//             tableint a = 0, b = 0;
//             for (tableint i = 0; i < (tableint)N; ++i) {
//                 if (cluster[i] == 0) mapA[i] = a++;
//                 else                  mapB[i] = b++;
//             }
//         }

//         // Create two empty indexes that clone the *layout and params*.
//         // Set capacity to 1M nodes for future additions
//         int cap = 1000000;
//         auto A = cloneSkeleton(spaceA_, cap);
//         auto B = cloneSkeleton(spaceB_, cap);

//         // Copy per-element blocks (level-0 memory including links, vector, label) and allocate/copy upper layers.
//         copyBlocks(*A, mapA, cluster, 0);
//         copyBlocks(*B, mapB, cluster, 1);

//         // Prune edges to be intra-cluster and remap neighbor IDs to the child's new ID space.
//         pruneAndRemap(*A, *orig_, mapA, cluster, 0);
//         pruneAndRemap(*B, *orig_, mapB, cluster, 1);

//         return { std::move(A), std::move(B) };
//     }

// private:
//     hnswlib::HierarchicalNSW<dist_t>* orig_;
//     hnswlib::SpaceInterface<dist_t> *spaceA_;
//     hnswlib::SpaceInterface<dist_t> *spaceB_;
//     int dim_;

//     // Allocate a new empty index with the same layout/params as `orig_`, capacity = cap.
//     std::unique_ptr<hnswlib::HierarchicalNSW<dist_t>> cloneSkeleton(
//         hnswlib::SpaceInterface<dist_t>* space, 
//         size_t cap) {

//         using tableint = hnswlib::tableint;
//         auto dst = std::make_unique<hnswlib::HierarchicalNSW<dist_t>>(space, cap, orig_->M_, orig_->ef_construction_);

        
//         if (!dst->data_level0_memory_) throw std::bad_alloc();
//         if (!dst->linkLists_) throw std::bad_alloc();
        
//         return dst;
//     }

//     // Copy the raw element blocks from `orig_` to `dst`, for nodes in `cluster==cluster_id`.
//     // Also allocate/copy upper-layer blocks and set element_levels_. External Labels are preserved.
//     void copyBlocks(hnswlib::HierarchicalNSW<dist_t>& dst,
//                     const std::vector<hnswlib::tableint>& idmap,
//                     const std::vector<uint8_t>& cluster,
//                     uint8_t cluster_id) {
//         using tableint = hnswlib::tableint;

//         const size_t N      = cluster.size();
//         const size_t stride = orig_->size_data_per_element_;

//         dst.maxlevel_        = -1;
//         dst.enterpoint_node_ = (tableint)-1;

//         for (tableint oldId = 0; oldId < (tableint)N; ++oldId) {
//             if (cluster[oldId] != cluster_id) continue;
//             const tableint newId = idmap[oldId];

//             // Copy the entire level-0 element memory (links0 + vector payload + external label)
//             std::memcpy(dst.data_level0_memory_ + (size_t)newId * stride,
//                         orig_->data_level0_memory_ + (size_t)oldId * stride,
//                         stride);

//             // Preserve element level and allocate/copy upper layers if needed
//             const int lvl = orig_->element_levels_[oldId];
//             dst.element_levels_[newId] = lvl;

//             if (lvl > 0) {
//                 const size_t bytes = (size_t)lvl * orig_->size_links_per_element_;
//                 dst.linkLists_[newId] = (char*)std::malloc(bytes);
//                 if (!dst.linkLists_[newId]) throw std::bad_alloc();
//                 std::memcpy(dst.linkLists_[newId], orig_->linkLists_[oldId], bytes);
//             } else {
//                 dst.linkLists_[newId] = nullptr;
//             }

//             // preserve external labels
//             hnswlib::labeltype orig_label = orig_->getExternalLabel(oldId);
//             dst.setExternalLabel(newId, orig_label);
//             dst.label_lookup_[orig_label] = newId;

//             // Increment element count
//             dst.cur_element_count++;

//              // Track maxlevel_ and enterpoint_node_ inline
//             if (lvl > dst.maxlevel_) {
//                 dst.maxlevel_        = lvl;
//                 dst.enterpoint_node_ = newId;
//             }
//         }
//     }

//     // Remove cross-cluster neighbors (update linklist) and remap kept neighbors to the child's id space.
//     static void pruneAndRemap(hnswlib::HierarchicalNSW<dist_t>& dst,
//                               const hnswlib::HierarchicalNSW<dist_t>& orig,
//                               const std::vector<hnswlib::tableint>& idmap,
//                               const std::vector<uint8_t>& cluster,
//                               uint8_t cluster_id) {
//         using tableint        = hnswlib::tableint;
//         using linklistsizeint = hnswlib::linklistsizeint;

//         const size_t N = cluster.size();

//         for (tableint oldId = 0; oldId < (tableint)N; ++oldId) {
//             if (cluster[oldId] != cluster_id) continue;
//             const tableint newId = idmap[oldId];
//             const int maxLev = dst.element_levels_[newId];

//             for (int lvl = 0; lvl <= maxLev; ++lvl) {
//                 // Read source neighbor list (from original)
//                 linklistsizeint* src_ll   = get_linklist_at_level(orig, oldId, lvl);
//                 unsigned short    sz      = get_list_count(orig, src_ll);
//                 auto*             src_nei = (tableint*)(src_ll + 1);

//                 // Destination adjacency list to rewrite (already copied)
//                 linklistsizeint* dst_ll = (lvl == 0) ? dst.get_linklist0(newId) : dst.get_linklist(newId, lvl);
//                 auto*            dst_nei = (tableint*)(dst_ll + 1);

//                 unsigned short kept = 0;
//                 for (unsigned short j = 0; j < sz; ++j) {
//                     const tableint nb = src_nei[j];
//                     if (cluster[nb] != cluster_id) continue;        // drop cross-cluster
//                     const tableint nb_new = idmap[nb];
//                     dst_nei[kept++] = nb_new;                  // remap
//                 }
//                 set_list_count(dst, dst_ll, kept);
//                 // zero tail memory for debugging purposes
//                 for (unsigned short j = kept; j < sz; ++j) dst_nei[j] = 0;
//             }
//         }
//     }

//     static inline hnswlib::linklistsizeint*
//     get_linklist_at_level(const hnswlib::HierarchicalNSW<dist_t>& idx,
//                           hnswlib::tableint internal_id, int level) {
//         return (level == 0) ? idx.get_linklist0(internal_id)
//                             : idx.get_linklist(internal_id, level);
//     }

//     static inline unsigned short
//     get_list_count(const hnswlib::HierarchicalNSW<dist_t>& idx,
//                    hnswlib::linklistsizeint* ll) {
//         return idx.getListCount(ll);
//     }

//     static inline void
//     set_list_count(hnswlib::HierarchicalNSW<dist_t>& idx,
//                    hnswlib::linklistsizeint* ll, unsigned short count) {
//         idx.setListCount(ll, count);
//     }
// };

// } // namespace hnsw_splitter

