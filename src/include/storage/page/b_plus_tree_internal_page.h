//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_internal_page.h
//
// Identification: src/include/storage/page/b_plus_tree_internal_page.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <queue>
#include <string>

#include "storage/page/b_plus_tree_page.h"

namespace bustub {

#define B_PLUS_TREE_INTERNAL_PAGE_TYPE BPlusTreeInternalPage<KeyType, ValueType, KeyComparator>
#define INTERNAL_PAGE_HEADER_SIZE 12
#define INTERNAL_PAGE_SLOT_CNT \
  ((BUSTUB_PAGE_SIZE - INTERNAL_PAGE_HEADER_SIZE) / ((int)(sizeof(KeyType) + sizeof(ValueType))))  // NOLINT

/**
 * 在内部页中存储 `n` 个索引键和 `n + 1` 个子指针（page_id）。
 * 指针 PAGE_ID(i) 指向一个子树，该子树中的所有键 K 满足：
 * K(i) <= K < K(i+1)。
 * 注意：由于键的数量不等于子指针的数量，key_array_ 中的第一个键始终无效。
 * 换句话说，任何搜索/查找都应忽略第一个键。
 *
 * 内部页格式（键按升序存储）：
 *  ---------
 * | HEADER |
 *  ---------
 *  ------------------------------------------
 * | KEY(1)(无效) | KEY(2) | ... | KEY(n) |
 *  ------------------------------------------
 *  ---------------------------------------------
 * | PAGE_ID(1) | PAGE_ID(2) | ... | PAGE_ID(n) |
 *  ---------------------------------------------
 */
INDEX_TEMPLATE_ARGUMENTS
class BPlusTreeInternalPage : public BPlusTreePage {
 public:
  // Delete all constructor / destructor to ensure memory safety
  BPlusTreeInternalPage() = delete;
  BPlusTreeInternalPage(const BPlusTreeInternalPage &other) = delete;

  void Init(int max_size = INTERNAL_PAGE_SLOT_CNT);

  auto KeyAt(int index) const -> KeyType;

  void SetKeyAt(int index, const KeyType &key);

  /**
   * @param value 要搜索的值
   * @return 对应于指定值的索引
   */
  auto ValueIndex(const ValueType &value) const -> int;

  auto KeyIndex(const KeyType &key,const KeyComparator& cmp) const -> int;

  auto ValueAt(int index) const -> ValueType;

  void SetValueAt(int index, const ValueType &value);

  /**
   * @brief 仅用于测试，返回表示该内部页中所有键的字符串，格式为 "(key1,key2,key3,...)"
   *
   * @return 当前内部页中所有键的字符串表示
   */
  auto ToString() const -> std::string {
    std::string kstr = "(";
    bool first = true;

    // First key of internal page is always invalid
    for (int i = 1; i < GetSize(); i++) {
      KeyType key = KeyAt(i);
      if (first) {
        first = false;
      } else {
        kstr.append(",");
      }

      kstr.append(std::to_string(key.ToString()));
    }
    kstr.append(")");

    return kstr;
  }

 private:
  // Array members for page data.
  KeyType key_array_[INTERNAL_PAGE_SLOT_CNT];
  ValueType page_id_array_[INTERNAL_PAGE_SLOT_CNT];
  // （2025 春季）如有需要，可在下方自由添加更多字段和辅助函数
};

}  // namespace bustub
