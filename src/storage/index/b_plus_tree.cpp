//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree.cpp
//
// Identification: src/storage/index/b_plus_tree.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "storage/index/b_plus_tree.h"
#include "buffer/traced_buffer_pool_manager.h"
#include "storage/index/b_plus_tree_debug.h"

namespace bustub {

FULL_INDEX_TEMPLATE_ARGUMENTS
BPLUSTREE_TYPE::BPlusTree(std::string name, page_id_t header_page_id, BufferPoolManager *buffer_pool_manager,
                          const KeyComparator &comparator, int leaf_max_size, int internal_max_size)
    : bpm_(std::make_shared<TracedBufferPoolManager>(buffer_pool_manager)),
      index_name_(std::move(name)),
      comparator_(std::move(comparator)),
      leaf_max_size_(leaf_max_size),
      internal_max_size_(internal_max_size),
      header_page_id_(header_page_id) {
  WritePageGuard guard = bpm_->WritePage(header_page_id_);
  auto root_page = guard.AsMut<BPlusTreeHeaderPage>();
  root_page->root_page_id_ = INVALID_PAGE_ID;
}

/**
 * @brief 辅助函数，用于判断当前 B+ 树是否为空
 * @return 如果该 B+ 树中没有键值对，则返回 true
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::IsEmpty() const -> bool {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  ReadPageGuard guard = bpm_->ReadPage(header_page_id_);
  auto root_page = guard.As<BPlusTreeHeaderPage>();
  return root_page->root_page_id_ == INVALID_PAGE_ID;
}

/*****************************************************************************
 * SEARCH
 *****************************************************************************/
/**
 * @brief 返回与输入键关联的唯一值
 *
 * 该方法用于点查询（point query）
 *
 * @param key 输入键
 * @param[out] result 存储与输入键关联的唯一值的向量（如果值存在）
 * @return true 表示键存在
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::GetValue(const KeyType &key, std::vector<ValueType> *result) -> bool {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  //  Declaration of context instance. Using the Context is not necessary but advised.
  if (IsEmpty()) {
    return false;
  }
  Context ctx;
  page_id_t root_page_id = INVALID_PAGE_ID;
  {
    ReadPageGuard guard = bpm_->ReadPage(header_page_id_);
    auto header_page = guard.As<BPlusTreeHeaderPage>();
    root_page_id = header_page->root_page_id_;
  }
  ReadPageGuard idx_guard = bpm_->ReadPage(root_page_id);
  auto node = idx_guard.As<BPlusTreePage>();
  ctx.read_set_.emplace_back(std::move(idx_guard));
  while (!node->IsLeafPage()) {
    auto internal_node = reinterpret_cast<const InternalPage *>(node);
    page_id_t next_page_id = internal_node->ValueAt(internal_node->KeyIndex(key, comparator_));
    idx_guard = bpm_->ReadPage(next_page_id);
    node = idx_guard.As<BPlusTreePage>();
    ctx.read_set_.emplace_back(std::move(idx_guard));
    ctx.read_set_.pop_front();
  }
  auto leaf_node = reinterpret_cast<const LeafPage *>(node);
  auto leaf_idx = leaf_node->KeyIndex(key, comparator_);
  if (leaf_idx >= static_cast<int>(leaf_node->GetSize())) {
    return false;
  }
  if (leaf_node->IsInTombstones(leaf_idx)) {
    return false;
  }
  if (comparator_(leaf_node->KeyAt(leaf_idx), key) != 0) {
    return false;
  }
  result->emplace_back(leaf_node->ValueAt(leaf_idx));
  ctx.read_set_.clear();
  return true;
}

/*****************************************************************************
 * INSERTION
 *****************************************************************************/
/**
 * @brief 向 B+ 树中插入一个键值对
 *
 * 如果当前树为空，则创建新树，更新根页面 ID 并插入条目；
 * 否则，将键值对插入到叶子页中。
 *
 * @param key 要插入的键
 * @param value 与键关联的值
 * @return 由于只支持唯一键，如果用户尝试插入重复键则返回 false；否则返回 true
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Insert(const KeyType &key, const ValueType &value) -> bool {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  //   Declaration of context instance. Using the Context is not necessary but advised.
  Context ctx;
  {
    if (IsEmpty()) {
      ctx.header_page_ = bpm_->WritePage(header_page_id_);
      auto header_page = ctx.header_page_->AsMut<BPlusTreeHeaderPage>();
      auto new_page_id = bpm_->NewPage();
      auto new_page_guard = bpm_->WritePage(new_page_id);
      auto new_page = new_page_guard.AsMut<LeafPage>();
      new_page->Init(leaf_max_size_);
      new_page->SetKeyAt(0, key);
      new_page->SetValueAt(0, value);
      new_page->SetSize(1);
      header_page->root_page_id_ = new_page_id;
      return true;
    }
  }
  if (!OptimisticCrabbing(ctx, key, Operation::INSERT)) {
    PessimisticCrabbing(ctx, key, Operation::INSERT);
  }
  auto leaf_node = ctx.write_set_.back().AsMut<LeafPage>();
  auto idx = leaf_node->KeyIndex(key, comparator_);
  auto size = leaf_node->GetSize();
  if (idx < size && comparator_(leaf_node->KeyAt(idx), key) == 0) {
    if (leaf_node->IsInTombstones(idx)) {
      leaf_node->SetValueAt(idx, value);
      leaf_node->RemoveTombstone(idx);
      return true;
    }
    return false;
  }
  for (int i = size; i > idx; --i) {
    leaf_node->SetKeyAt(i, leaf_node->KeyAt(i - 1));
    leaf_node->SetValueAt(i, leaf_node->ValueAt(i - 1));
  }
  leaf_node->SetKeyAt(idx, key);
  leaf_node->SetValueAt(idx, value);
  leaf_node->ShiftTombstonesForInsert(idx);
  leaf_node->ChangeSizeBy(1);
  if(leaf_node->GetSize() <= leaf_max_size_){
    return true;
  }
  auto new_page_id = bpm_->NewPage();
  auto new_page_guard = bpm_->WritePage(new_page_id);
  auto new_page_node = new_page_guard.AsMut<LeafPage>();
  new_page_node->Init(leaf_max_size_);
  size = leaf_node->GetSize();
  int split_idx = size / 2;
  int move_count = size - split_idx;
  for (int i = 0; i < move_count; ++i) {
    int old_index = split_idx + i;
    new_page_node->SetKeyAt(i, leaf_node->KeyAt(old_index));
    new_page_node->SetValueAt(i, leaf_node->ValueAt(old_index));
    if (leaf_node->IsInTombstones(old_index)) {
      new_page_node->AddTombstone(i);
    }
  }
  leaf_node->SetSize(split_idx);
  leaf_node->ClearInvalidTombstones();
  new_page_node->SetSize(move_count);
  new_page_node->SetNextPageId(leaf_node->GetNextPageId());
  leaf_node->SetNextPageId(new_page_id);
  KeyType split_key = new_page_node->KeyAt(0);
  page_id_t left_page_id = ctx.write_set_.back().GetPageId();
  page_id_t right_page_id = new_page_id;
  ctx.write_set_.pop_back();
  while (true) {
    if (ctx.write_set_.empty()) {
      if (!ctx.header_page_.has_value()) {
        ctx.header_page_ = bpm_->WritePage(header_page_id_);
      }
      auto header_page = ctx.header_page_->template AsMut<BPlusTreeHeaderPage>();
      auto new_root_id = bpm_->NewPage();
      auto new_root_guard = bpm_->WritePage(new_root_id);
      auto new_root_page = new_root_guard.template AsMut<InternalPage>();
      new_root_page->Init(internal_max_size_);
      new_root_page->SetKeyAt(1, split_key);
      new_root_page->SetValueAt(0, left_page_id);
      new_root_page->SetValueAt(1, right_page_id);
      new_root_page->SetSize(2);
      header_page->root_page_id_ = new_root_id;
      return true;
    }
    auto parent_page_guard = std::move(ctx.write_set_.back());
    ctx.write_set_.pop_back();
    auto parent_page = parent_page_guard.template AsMut<InternalPage>();
    int target_idx = 1;
    while (target_idx < parent_page->GetSize() && comparator_(parent_page->KeyAt(target_idx), split_key) < 0) {
      target_idx++;
    }
    for (int i = parent_page->GetSize(); i > target_idx; --i) {
      parent_page->SetKeyAt(i, parent_page->KeyAt(i - 1));
      parent_page->SetValueAt(i, parent_page->ValueAt(i - 1));
    }
    parent_page->SetKeyAt(target_idx, split_key);
    parent_page->SetValueAt(target_idx, right_page_id);
    parent_page->ChangeSizeBy(1);

    if (parent_page->GetSize() <= internal_max_size_) {
      return true;
    }
    auto new_parent_page_id = bpm_->NewPage();
    auto new_parent_page_guard = bpm_->WritePage(new_parent_page_id);
    auto new_parent_page = new_parent_page_guard.template AsMut<InternalPage>();
    new_parent_page->Init(internal_max_size_);

    int mid = parent_page->GetSize() / 2;
    KeyType push_up_key = parent_page->KeyAt(mid);  // 这个 Key 会被踢上去
    new_parent_page->SetValueAt(0, parent_page->ValueAt(mid));

    int next_idx = 1;
    for (int i = mid + 1; i < parent_page->GetSize(); ++i) {
      new_parent_page->SetKeyAt(next_idx, parent_page->KeyAt(i));
      new_parent_page->SetValueAt(next_idx, parent_page->ValueAt(i));
      next_idx++;
    }

    new_parent_page->SetSize(next_idx);
    parent_page->SetSize(mid);  // 砍掉 mid 及其之后的内容

    // 准备进入下一轮循环，向上汇报
    split_key = push_up_key;
    left_page_id = parent_page_guard.GetPageId();  // 注意：parent_page_guard 还在作用域内，可以直接拿 ID
    right_page_id = new_parent_page_id;
  }
  return false;
}

/*****************************************************************************
 * REMOVE
 *****************************************************************************/
/**
 * @brief Delete key & value pair associated with input key
 * If current tree is empty, return immediately.
 * If not, User needs to first find the right leaf page as deletion target, then
 * delete entry from leaf page. Remember to deal with redistribute or merge if
 * necessary.
 *
 * @param key input key
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
void BPLUSTREE_TYPE::Remove(const KeyType &key) {
  // Declaration of context instance.
  Context ctx;
  UNIMPLEMENTED("TODO(P2): Add implementation.");
}

/*****************************************************************************
 * INDEX ITERATOR
 *****************************************************************************/
/**
 * @brief 输入参数为空。首先找到最左侧的叶子节点，然后构造索引迭代器。
 *
 * 你可能会在实现任务 #3 时顺便实现这个函数。
 *
 * @return : 索引迭代器
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Begin() -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @brief Input parameter is low key, find the leaf page that contains the input key
 * first, then construct index iterator
 * @return : index iterator
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Begin(const KeyType &key) -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @brief Input parameter is void, construct an index iterator representing the end
 * of the key/value pair in the leaf node
 * @return : index iterator
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::End() -> INDEXITERATOR_TYPE { UNIMPLEMENTED("TODO(P2): Add implementation."); }

/**
 * @return Page id of the root of this tree
 *
 * You may want to implement this while implementing Task #3.
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::GetRootPageId() -> page_id_t {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  ReadPageGuard guard = bpm_->ReadPage(header_page_id_);
  auto root_page = guard.As<BPlusTreeHeaderPage>();
  return root_page->root_page_id_;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::OptimisticCrabbing(Context &ctx, const KeyType &key, Operation op) -> bool {
  // auto header_page_guard = bpm_->ReadPage(header_page_id_);
  auto header_page_guard = bpm_->ReadPage(header_page_id_);
  auto header_page = header_page_guard.As<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  header_page_guard.Drop();
  ReadPageGuard parent_guard = bpm_->ReadPage(cur_page_id);
  auto parent_page = parent_guard.As<BPlusTreePage>();
  ctx.read_set_.emplace_back(std::move(parent_guard));
  if (parent_page->IsLeafPage()) {
    ctx.read_set_.clear();
    return false;
  }
  while (true) {
    auto internal_page = reinterpret_cast<const InternalPage *>(parent_page);
    auto idx = internal_page->KeyIndex(key, comparator_);
    auto child_page_id = internal_page->ValueAt(idx);
    auto child_page_guard = bpm_->ReadPage(child_page_id);
    auto child_page = child_page_guard.template As<BPlusTreePage>();
    if (child_page->IsLeafPage()) {
      child_page_guard.Drop();
      auto leaf_write_guard = bpm_->WritePage(child_page_id);
      auto leaf_page = leaf_write_guard.template As<LeafPage>();
      if (leaf_page->IsSafe(op)) {
        ctx.write_set_.emplace_back(std::move(leaf_write_guard));
        ctx.read_set_.clear();
        return true;
      } else {
        ctx.read_set_.clear();
        return false;
      }
    }
    ctx.read_set_.emplace_back(std::move(child_page_guard));
    ctx.read_set_.pop_front();
    parent_page = child_page;
  }
  return false;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::PessimisticCrabbing(Context &ctx, const KeyType &key, Operation op) -> bool {
  // ctx.header_page_ = bpm_->WritePage(header_page_id_);
  if (!ctx.header_page_.has_value()) {
    ctx.header_page_ = bpm_->WritePage(header_page_id_);
  }
  auto header_page = ctx.header_page_->template AsMut<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  auto cur_page_guard = bpm_->WritePage(cur_page_id);
  auto cur_page = cur_page_guard.AsMut<BPlusTreePage>();
  if (cur_page->IsSafe(op)) {
    ctx.header_page_ = std::nullopt;
  }
  ctx.write_set_.emplace_back(std::move(cur_page_guard));
  while (!cur_page->IsLeafPage()) {
    auto internal_page = reinterpret_cast<const InternalPage *>(cur_page);
    auto idx = internal_page->KeyIndex(key, comparator_);
    auto child_page_id = internal_page->ValueAt(idx);

    auto child_page_guard = bpm_->WritePage(child_page_id);
    auto child_page = child_page_guard.template AsMut<BPlusTreePage>();

    if (child_page->IsSafe(op)) {
      ctx.write_set_.clear();
      ctx.header_page_ = std::nullopt;
    }
    ctx.write_set_.emplace_back(std::move(child_page_guard));
    cur_page = child_page;
  }
  return true;
}

template class BPlusTree<GenericKey<4>, RID, GenericComparator<4>>;

template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 3>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 2>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, 1>;
template class BPlusTree<GenericKey<8>, RID, GenericComparator<8>, -1>;

template class BPlusTree<GenericKey<16>, RID, GenericComparator<16>>;

template class BPlusTree<GenericKey<32>, RID, GenericComparator<32>>;

template class BPlusTree<GenericKey<64>, RID, GenericComparator<64>>;

}  // namespace bustub
