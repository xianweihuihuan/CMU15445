//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_leaf_page.cpp
//
// Identification: src/storage/page/b_plus_tree_leaf_page.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include <sstream>

#include "common/exception.h"
#include "common/rid.h"
#include "storage/page/b_plus_tree_leaf_page.h"

namespace bustub {

/*****************************************************************************
 * HELPER METHODS AND UTILITIES
 *****************************************************************************/

/**
 * @brief 创建新叶子页后的初始化方法
 *
 * 在从缓冲池创建新叶子页后，必须调用初始化方法设置默认值，
 * 包括设置页面类型、将当前大小设为零、设置页面 ID/父页面 ID、
 * 设置下一个页面 ID 以及设置最大容量。
 *
 * @param max_size 叶子节点的最大容量
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::Init(int max_size) {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  SetPageType(IndexPageType::LEAF_PAGE);
  SetMaxSize(max_size);
  SetSize(0);
  next_page_id_ = INVALID_PAGE_ID;
  num_tombstones_ = 0;
}

/**
 * @brief 用于获取页面墓碑的辅助函数
 * @return 返回页面中待删除的最后 `NumTombs` 个键，按时间顺序排列（最旧的在前）
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::GetTombstones() const -> std::vector<KeyType> {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  std::vector<KeyType> ret;
  for (size_t i = 0; i < num_tombstones_; ++i) {
    ret.push_back(key_array_[tombstones_[i]]);
  }
  return ret;
}

/**
 * 设置/获取下一个页面 ID 的辅助方法
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::GetNextPageId() const -> page_id_t { return next_page_id_; }

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::SetNextPageId(page_id_t next_page_id) {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  next_page_id_ = next_page_id;
}

/*
 * 用于查找并返回与输入 "index"（即数组偏移量）对应的键的辅助方法
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::KeyAt(int index) const -> KeyType {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return key_array_[index];
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::SetKeyAt(int index, const KeyType &key) { key_array_[index] = key; }

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::ValueAt(int index) const -> ValueType { return rid_array_[index]; }

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::SetValueAt(int index, const ValueType &value) { rid_array_[index] = value; }

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::KeyIndex(const KeyType &key, const KeyComparator &cmp) const -> int {
  int left = 0;
  int right = GetSize() - 1;
  while (left <= right) {
    int mid = left + (right - left) / 2;
    if (cmp(key_array_[mid], key) < 0) {
      left = mid + 1;
    } else {
      right = mid - 1;
    }
  }
  return left;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::IsInTombstones(int index) const -> bool {
  size_t target = static_cast<size_t>(index);
  for (size_t i = 0; i < num_tombstones_; ++i) {
    if (tombstones_[i] == target) {
      return true;
    }
  }
  return false;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::RemoveTombstone(int index) {
  size_t target = static_cast<size_t>(index);
  for (size_t i = 0; i < num_tombstones_; ++i) {
    if (tombstones_[i] == target) {
      for (size_t j = i; j < num_tombstones_ - 1; ++j) {
        tombstones_[j] = tombstones_[j + 1];
      }
      num_tombstones_--;
      return;
    }
  }
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::ShiftTombstonesForInsert(int insert_idx) {
  size_t threshold = static_cast<size_t>(insert_idx);
  for (size_t i = 0; i < num_tombstones_; ++i) {
    if (tombstones_[i] >= threshold) {
      tombstones_[i]++;
    }
  }
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::ClearInvalidTombstones() {
  size_t valid_count = 0;
  for (size_t i = 0; i < num_tombstones_; ++i) {
    if (tombstones_[i] < static_cast<size_t>(GetSize())) {
      tombstones_[valid_count++] = tombstones_[i];
    }
  }
  num_tombstones_ = valid_count;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::AddTombstone(int index) { tombstones_[num_tombstones_++] = index; }

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::IsSafe(Operation op) const -> bool {
  if (op == Operation::INSERT) {
    return GetSize() < GetMaxSize() - 1;
  } else if (op == Operation::DELETE) {
    if (static_cast<long int>(num_tombstones_) < NumTombs) {
      return true;
    } else {
      int future_size = GetSize() - num_tombstones_ - 1;
      return future_size >= GetMinSize();
    }
  }
  return true;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_LEAF_PAGE_TYPE::ApplyTombstones() {
  int sidx = 0;
  int fidx = 0;
  int cur_size = GetSize();
  for (; fidx < cur_size; ++fidx) {
    if (!IsInTombstones(fidx)) {
      key_array_[sidx] = key_array_[fidx];
      rid_array_[sidx] = rid_array_[fidx];
      ++sidx;
    }
  }
  num_tombstones_ = 0;
  SetSize(sidx);
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_LEAF_PAGE_TYPE::GetTombstonesCount() const -> int { return num_tombstones_; }

template class BPlusTreeLeafPage<GenericKey<4>, RID, GenericComparator<4>>;

template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 3>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 2>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, 1>;
template class BPlusTreeLeafPage<GenericKey<8>, RID, GenericComparator<8>, -1>;

template class BPlusTreeLeafPage<GenericKey<16>, RID, GenericComparator<16>>;

template class BPlusTreeLeafPage<GenericKey<32>, RID, GenericComparator<32>>;

template class BPlusTreeLeafPage<GenericKey<64>, RID, GenericComparator<64>>;
}  // namespace bustub
