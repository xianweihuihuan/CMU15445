//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree_page.cpp
//
// Identification: src/storage/page/b_plus_tree_page.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "storage/page/b_plus_tree_page.h"

namespace bustub {

/*
 * 用于获取/设置页面类型的辅助方法
 * 页面类型的枚举类定义在 b_plus_tree_page.h 中
 */
auto BPlusTreePage::IsLeafPage() const -> bool {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return page_type_ == IndexPageType::LEAF_PAGE;
}
void BPlusTreePage::SetPageType(IndexPageType page_type) {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  page_type_ = page_type;
}

/*
 * 用于获取/设置页面大小的辅助方法（即该页面中存储的键值对数量）
 */
auto BPlusTreePage::GetSize() const -> int {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return size_;
}
void BPlusTreePage::SetSize(int size) {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  size_ = size;
}
void BPlusTreePage::ChangeSizeBy(int amount) {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  size_ += amount;
  assert(size_ >= 0);
}

/*
 * 用于获取/设置页面最大容量（键值对最大数量）的辅助方法
 */
auto BPlusTreePage::GetMaxSize() const -> int {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return max_size_;
}
void BPlusTreePage::SetMaxSize(int size) {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  max_size_ = size;
}

/*
 * 用于获取页面最小容量的辅助方法
 * 通常，最小容量 = 最大容量 / 2
 * 但你使用 ceil() 还是 floor() 取整取决于具体实现
 */
auto BPlusTreePage::GetMinSize() const -> int {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  if (IsLeafPage()) {
    return max_size_ / 2;
  }
  return (max_size_ + 1) / 2;
}

auto BPlusTreePage::IsSafe(Operation op) const -> bool{
  if(op == Operation::INSERT){
    return GetSize() < GetMaxSize();
  } else if (op == Operation::DELETE) {
    return GetSize() > GetMinSize();
  }
  return true;
}

}  // namespace bustub
