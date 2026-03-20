//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_internal_page.cpp
//
// Identification: src/storage/page/b_plus_tree_internal_page.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include <iostream>
#include <sstream>

#include "common/exception.h"
#include "storage/page/b_plus_tree_internal_page.h"

namespace bustub {
/*****************************************************************************
 * HELPER METHODS AND UTILITIES
 *****************************************************************************/

/**
 * @brief 创建新内部页后的初始化方法。
 *
 * 将必要的头部信息写入新创建的页面，
 * 包括设置页面类型、当前大小、页面 ID、父页面 ID 以及最大页面容量，
 * 必须在新页面创建后调用，以确保生成有效的 BPlusTreeInternalPage。
 *
 * @param max_size 页面最大容量
 */
INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::Init(int max_size) {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  SetPageType(IndexPageType::INTERNAL_PAGE);
  SetMaxSize(max_size);
  SetSize(0);
}

/**
 * @brief 获取/设置与输入 "index"（即数组偏移量）对应的键的辅助方法。
 *
 * @param index 要获取的键的索引，索引必须非零
 * @return 对应索引的键
 */
INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::KeyAt(int index) const -> KeyType {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return key_array_[index];
}

/**
 * @brief 设置指定索引处的键。
 *
 * @param index 要设置的键的索引，索引必须非零
 * @param key 键的新值
 */
INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetKeyAt(int index, const KeyType &key) {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  key_array_[index] = key;
}

/**
 * @brief 获取与输入 "index"（即数组偏移量）对应的值的辅助方法。
 *
 * @param index 要获取的值的索引
 * @return 对应索引的值
 */
INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueAt(int index) const -> ValueType {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return page_id_array_[index];
}

INDEX_TEMPLATE_ARGUMENTS
void B_PLUS_TREE_INTERNAL_PAGE_TYPE::SetValueAt(int index, const ValueType &value) { page_id_array_[index] = value; }

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::ValueIndex(const ValueType &value) const -> int {
  for (int i = 0; i < GetSize(); ++i) {
    if (page_id_array_[i] == value) {
      return i;
    }
  }
  return -1;
}

INDEX_TEMPLATE_ARGUMENTS
auto B_PLUS_TREE_INTERNAL_PAGE_TYPE::KeyIndex(const KeyType &key, const KeyComparator &cmp) const -> int {
  int left = 1;
  int right = GetSize() - 1;
  while (left <= right) {
    int mid = left + (right - left) / 2;
    if (cmp(key_array_[mid], key) > 0) {
      right = mid - 1;
    } else {
      left = mid + 1;
    }
  }
  return right;
}

// valuetype for internalNode should be page id_t
template class BPlusTreeInternalPage<GenericKey<4>, page_id_t, GenericComparator<4>>;
template class BPlusTreeInternalPage<GenericKey<8>, page_id_t, GenericComparator<8>>;
template class BPlusTreeInternalPage<GenericKey<16>, page_id_t, GenericComparator<16>>;
template class BPlusTreeInternalPage<GenericKey<32>, page_id_t, GenericComparator<32>>;
template class BPlusTreeInternalPage<GenericKey<64>, page_id_t, GenericComparator<64>>;
}  // namespace bustub
