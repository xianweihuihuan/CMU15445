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
  ReadPageGuard guard = bpm_->ReadPage(header_page_id_);
  auto header_page = guard.As<BPlusTreeHeaderPage>();
  root_page_id = header_page->root_page_id_;
  ReadPageGuard idx_guard = bpm_->ReadPage(root_page_id);
  guard.Drop();
  auto node = idx_guard.As<BPlusTreePage>();
  ctx.read_set_.emplace_back(std::move(idx_guard));
  while (!node->IsLeafPage()) {
    auto internal_node = reinterpret_cast<const InternalPage *>(node);
    page_id_t next_page_id = internal_node->ValueAt(internal_node->KeyIndex(key, comparator_));
    ReadPageGuard next_guard = bpm_->ReadPage(next_page_id);
    node = next_guard.As<BPlusTreePage>();
    ctx.read_set_.emplace_back(std::move(next_guard));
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
  // LOG_DEBUG("插入元素");
  if (IsEmpty()) {
    ctx.header_page_ = bpm_->WritePage(header_page_id_);
    auto header_page = ctx.header_page_->AsMut<BPlusTreeHeaderPage>();
    if (header_page->root_page_id_ == INVALID_PAGE_ID) {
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
    ctx.header_page_ = std::nullopt;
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
  if (leaf_node->GetSize() < leaf_max_size_) {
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
  auto child_guard = std::move(ctx.write_set_.back());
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
      child_guard.Drop();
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

    if (parent_page->GetSize() < internal_max_size_) {
      return true;
    }
    auto new_parent_page_id = bpm_->NewPage();
    auto new_parent_page_guard = bpm_->WritePage(new_parent_page_id);
    auto new_parent_page = new_parent_page_guard.template AsMut<InternalPage>();
    new_parent_page->Init(internal_max_size_);

    int mid = parent_page->GetSize() / 2;
    KeyType push_up_key = parent_page->KeyAt(mid);
    new_parent_page->SetValueAt(0, parent_page->ValueAt(mid));

    int next_idx = 1;
    for (int i = mid + 1; i < parent_page->GetSize(); ++i) {
      new_parent_page->SetKeyAt(next_idx, parent_page->KeyAt(i));
      new_parent_page->SetValueAt(next_idx, parent_page->ValueAt(i));
      next_idx++;
    }

    new_parent_page->SetSize(next_idx);
    parent_page->SetSize(mid);
    split_key = push_up_key;
    left_page_id = parent_page_guard.GetPageId();
    right_page_id = new_parent_page_id;
    child_guard = std::move(parent_page_guard);
  }
  return false;
}

/*****************************************************************************
 * REMOVE
 *****************************************************************************/
/**
 * @brief 删除与输入 key 关联的键值对
 *
 * 如果当前 B+ 树为空，则直接返回。
 * 否则，需要先找到包含该 key 的叶子节点作为删除目标，
 * 然后从该叶子节点中删除对应的条目。
 * 如果删除后不满足节点大小约束，需要进行重新分配（redistribute）
 * 或合并（merge）操作。
 *
 * @param key 输入的 key
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
void BPLUSTREE_TYPE::Remove(const KeyType &key) {
  // Declaration of context instance.
  //LOG_DEBUG("删除");
  Context ctx;
  WritePageGuard header_guard = bpm_->WritePage(header_page_id_);
  ctx.header_page_ = std::move()
  ctx.root_page_id_ = ctx.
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
auto BPLUSTREE_TYPE::Begin() -> INDEXITERATOR_TYPE {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  auto header_page_guard = bpm_->ReadPage(header_page_id_);
  auto header_page = header_page_guard.As<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  if (cur_page_id == INVALID_PAGE_ID) {
    return End();
  }
  auto cur_page_guard = bpm_->ReadPage(cur_page_id);
  header_page_guard.Drop();
  auto cur_page = cur_page_guard.As<BPlusTreePage>();
  while (!cur_page->IsLeafPage()) {
    auto internal_page = cur_page_guard.As<InternalPage>();
    cur_page_id = internal_page->ValueAt(0);
    auto next_guard = bpm_->ReadPage(cur_page_id);
    cur_page_guard = std::move(next_guard);
    cur_page = cur_page_guard.As<BPlusTreePage>();
  }
  auto leaf_page = cur_page_guard.As<LeafPage>();
  bool is_tombstone = (leaf_page->GetSize() > 0 && leaf_page->IsInTombstones(0));
  INDEXITERATOR_TYPE tmp(bpm_, cur_page_id, 0, std::move(cur_page_guard));
  if (is_tombstone) {
    ++tmp;
  }
  return tmp;
}

/**
 * @brief 输入参数为下界 key（low key）。首先找到包含该 key 的叶子节点，
 * 然后构造一个索引迭代器。
 *
 * @return : 索引迭代器
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::Begin(const KeyType &key)
    -> INDEXITERATOR_TYPE {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  auto header_page_guard = bpm_->ReadPage(header_page_id_);
  auto header_page = header_page_guard.As<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  if (cur_page_id == INVALID_PAGE_ID) {
    return End();
  }
  auto cur_page_guard = bpm_->ReadPage(cur_page_id);
  header_page_guard.Drop();
  auto cur_page = cur_page_guard.As<BPlusTreePage>();
  while (!cur_page->IsLeafPage()) {
    auto internal_page = cur_page_guard.As<InternalPage>();
    auto idx = internal_page->KeyIndex(key, comparator_);
    cur_page_id = internal_page->ValueAt(idx);
    auto next_guard = bpm_->ReadPage(cur_page_id);
    cur_page_guard = std::move(next_guard);
    cur_page = cur_page_guard.As<BPlusTreePage>();
  }
  auto leaf_page = cur_page_guard.As<LeafPage>();
  auto idx = leaf_page->KeyIndex(key, comparator_);
  bool is_tombstone = (leaf_page->GetSize() > 0 && leaf_page->IsInTombstones(idx));
  INDEXITERATOR_TYPE tmp(bpm_, cur_page_id, idx, std::move(cur_page_guard));
  if (is_tombstone) {
    ++tmp;
  }
  return tmp;
}

/**
 * @brief 输入参数为空，构造一个表示叶子节点中键值对“末尾位置”的索引迭代器
 *
 * @return : 索引迭代器
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::End() -> INDEXITERATOR_TYPE { return INDEXITERATOR_TYPE(INVALID_PAGE_ID, 0); }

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
  // LOG_DEBUG("乐观");
  auto header_page_guard = bpm_->ReadPage(header_page_id_);
  auto header_page = header_page_guard.As<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  if (cur_page_id == INVALID_PAGE_ID) {
    return false;
  }
  // LOG_DEBUG("获取根节点");
  ReadPageGuard parent_guard = bpm_->ReadPage(cur_page_id);
  header_page_guard.Drop();
  auto parent_page = parent_guard.As<BPlusTreePage>();
  ctx.read_set_.emplace_back(std::move(parent_guard));
  if (parent_page->IsLeafPage()) {
    // LOG_DEBUG("根节点是叶子");
    ctx.read_set_.clear();
    return false;
  }
  // LOG_DEBUG("根节点不是叶子");
  while (true) {
    // LOG_DEBUG("循环");
    auto internal_page = reinterpret_cast<const InternalPage *>(parent_page);
    auto idx = internal_page->KeyIndex(key, comparator_);
    auto child_page_id = internal_page->ValueAt(idx);
    auto child_page_guard = bpm_->ReadPage(child_page_id);
    auto child_page = child_page_guard.template As<BPlusTreePage>();
    if (child_page->IsLeafPage()) {
      // LOG_DEBUG("孩子是叶子结点");
      child_page_guard.Drop();
      auto leaf_write_guard = bpm_->WritePage(child_page_id);
      // LOG_DEBUG("获取孩子写锁");
      auto leaf_page = leaf_write_guard.template As<LeafPage>();
      if (IsNodeSafe(leaf_page, op)) {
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
    parent_page = ctx.read_set_.back().template As<BPlusTreePage>();
  }
  return false;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::PessimisticCrabbing(Context &ctx, const KeyType &key, Operation op) -> bool {
  // LOG_DEBUG("悲观");
  if (!ctx.header_page_.has_value()) {
    ctx.header_page_ = bpm_->WritePage(header_page_id_);
  }
  auto header_page = ctx.header_page_->template AsMut<BPlusTreeHeaderPage>();
  auto cur_page_id = header_page->root_page_id_;
  if (cur_page_id == INVALID_PAGE_ID) {
    return false;
  }
  auto cur_page_guard = bpm_->WritePage(cur_page_id);
  auto cur_page = cur_page_guard.AsMut<BPlusTreePage>();
  if (IsNodeSafe(cur_page, op) && !cur_page->IsLeafPage()) {
    ctx.header_page_ = std::nullopt;
  }
  ctx.write_set_.emplace_back(std::move(cur_page_guard));
  while (!cur_page->IsLeafPage()) {
    auto internal_page = reinterpret_cast<const InternalPage *>(cur_page);
    auto idx = internal_page->KeyIndex(key, comparator_);
    auto child_page_id = internal_page->ValueAt(idx);

    auto child_page_guard = bpm_->WritePage(child_page_id);
    auto child_page = child_page_guard.template AsMut<BPlusTreePage>();

    if (IsNodeSafe(child_page, op)) {
      ctx.write_set_.clear();
      ctx.header_page_ = std::nullopt;
    }
    ctx.write_set_.emplace_back(std::move(child_page_guard));
    cur_page = child_page;
  }
  return true;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto BPLUSTREE_TYPE::IsNodeSafe(const BPlusTreePage *node, Operation op) const -> bool {
  if (op == Operation::INSERT) {
    return node->GetSize() < node->GetMaxSize() - 1;
  } else if (op == Operation::DELETE) {
    if (!node->IsLeafPage()) {
      return node->GetSize() > node->GetMinSize();
    } else {
      auto leaf_node = reinterpret_cast<const LeafPage *>(node);
      return leaf_node->IsSafe(op);
    }
  }
  return true;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
void BPLUSTREE_TYPE::HandleUnderflow(Context &ctx) {
  auto cur_page_guard = std::move(ctx.write_set_.back());
  ctx.write_set_.pop_back();
  auto cur_page = cur_page_guard.AsMut<BPlusTreePage>();
  auto cur_page_id = cur_page_guard.GetPageId();
  auto &parent_page_guard = ctx.write_set_.back();
  auto parent_page = parent_page_guard.AsMut<InternalPage>();
  auto idx = parent_page->ValueIndex(cur_page_id);
  int brother_page_idx = (idx > 0) ? idx - 1 : idx + 1;
  auto brother_page_id = parent_page->ValueAt(brother_page_idx);
  WritePageGuard brother_page_guard;
  if (idx > 0) {
    cur_page_guard.Drop();
    brother_page_guard = bpm_->WritePage(brother_page_id);
    cur_page_guard = bpm_->WritePage(cur_page_id);
    cur_page = cur_page_guard.AsMut<BPlusTreePage>();
  } else {
    brother_page_guard = bpm_->WritePage(brother_page_id);
  }
  auto brother_page = brother_page_guard.template AsMut<BPlusTreePage>();
  if (brother_page->IsLeafPage()) {
    auto leaf_page = brother_page_guard.template AsMut<LeafPage>();
    leaf_page->ApplyTombstones();
  }
  int total_size = brother_page->GetSize() + cur_page->GetSize();
  if (total_size >= cur_page->GetMaxSize()) {
    int csize = total_size / 2;
    int move_size = brother_page->GetSize() - csize;
    if (cur_page->IsLeafPage()) {
      auto cur_leaf_page = cur_page_guard.template AsMut<LeafPage>();
      auto bro_leaf_page = brother_page_guard.template AsMut<LeafPage>();
      if (idx == 0) {
        int cur_size = cur_leaf_page->GetSize();
        for (int i = 0; i < move_size; ++i) {
          cur_leaf_page->SetKeyAt(cur_size + i, bro_leaf_page->KeyAt(i));
          cur_leaf_page->SetValueAt(cur_size + i, bro_leaf_page->ValueAt(i));
        }
        for (int i = 0; i < csize; ++i) {
          bro_leaf_page->SetKeyAt(i, bro_leaf_page->KeyAt(i + move_size));
          bro_leaf_page->SetValueAt(i, bro_leaf_page->ValueAt(i + move_size));
        }
        parent_page->SetKeyAt(brother_page_idx, bro_leaf_page->KeyAt(0));
      } else {
        for (int i = cur_leaf_page->GetSize() - 1; i >= 0; --i) {
          cur_leaf_page->SetKeyAt(i + move_size, cur_leaf_page->KeyAt(i));
          cur_leaf_page->SetValueAt(i + move_size, cur_leaf_page->ValueAt(i));
        }
        for (int i = 0; i < move_size; ++i) {
          cur_leaf_page->SetKeyAt(i, bro_leaf_page->KeyAt(csize + i));
          cur_leaf_page->SetValueAt(i, bro_leaf_page->ValueAt(csize + i));
        }
        parent_page->SetKeyAt(idx, cur_leaf_page->KeyAt(0));
      }
      cur_leaf_page->ChangeSizeBy(move_size);
      bro_leaf_page->SetSize(csize);
    } else {
      auto cur_inter_page = cur_page_guard.template AsMut<InternalPage>();
      auto bro_inter_page = brother_page_guard.template AsMut<InternalPage>();
      if (idx == 0) {
        int cur_size = cur_inter_page->GetSize();
        for (int i = 0; i < move_size; ++i) {
          if (i != 0) {
            cur_inter_page->SetKeyAt(cur_size + i, bro_inter_page->KeyAt(i));
          }
          cur_inter_page->SetValueAt(cur_size + i, bro_inter_page->ValueAt(i));
        }
        cur_inter_page->SetKeyAt(cur_size, parent_page->KeyAt(brother_page_idx));
        parent_page->SetKeyAt(brother_page_idx, bro_inter_page->KeyAt(move_size));
        for (int i = 0; i < csize; ++i) {
          if (i != 0) {
            bro_inter_page->SetKeyAt(i, bro_inter_page->KeyAt(move_size + i));
          }
          bro_inter_page->SetValueAt(i, bro_inter_page->ValueAt(move_size + i));
        }
      } else {
        for (int i = cur_inter_page->GetSize() - 1; i >= 0; --i) {
          if (i != 0) {
            cur_inter_page->SetKeyAt(i + move_size, cur_inter_page->KeyAt(i));
          }
          cur_inter_page->SetValueAt(i + move_size, cur_inter_page->ValueAt(i));
        }
        cur_inter_page->SetKeyAt(move_size, parent_page->KeyAt(idx));
        parent_page->SetKeyAt(idx, bro_inter_page->KeyAt(csize));
        for (int i = 0; i < move_size; ++i) {
          if (i != 0) {
            cur_inter_page->SetKeyAt(i, bro_inter_page->KeyAt(csize + i));
          }
          cur_inter_page->SetValueAt(i, bro_inter_page->ValueAt(csize + i));
        }
      }
      cur_inter_page->ChangeSizeBy(move_size);
      bro_inter_page->SetSize(csize);
    }
  } else {
    auto delete_page_id = INVALID_PAGE_ID;
    if (cur_page->IsLeafPage()) {
      auto cur_leaf_page = cur_page_guard.template AsMut<LeafPage>();
      auto bro_leaf_page = brother_page_guard.template AsMut<LeafPage>();
      if (idx == 0) {
        int size = cur_leaf_page->GetSize();
        for (int i = 0; i < bro_leaf_page->GetSize(); i++) {
          cur_leaf_page->SetKeyAt(size + i, bro_leaf_page->KeyAt(i));
          cur_leaf_page->SetValueAt(size + i, bro_leaf_page->ValueAt(i));
        }
        cur_leaf_page->ChangeSizeBy(bro_leaf_page->GetSize());
        for (int i = brother_page_idx; i < parent_page->GetSize() - 1; ++i) {
          parent_page->SetKeyAt(i, parent_page->KeyAt(i + 1));
          parent_page->SetValueAt(i, parent_page->ValueAt(i + 1));
        }
        parent_page->SetSize(parent_page->GetSize() - 1);
        delete_page_id = brother_page_id;
        cur_leaf_page->SetNextPageId(bro_leaf_page->GetNextPageId());
      } else {
        int size = bro_leaf_page->GetSize();
        for (int i = 0; i < cur_leaf_page->GetSize(); i++) {
          bro_leaf_page->SetKeyAt(size + i, cur_leaf_page->KeyAt(i));
          bro_leaf_page->SetValueAt(size + i, cur_leaf_page->ValueAt(i));
        }
        bro_leaf_page->ChangeSizeBy(cur_leaf_page->GetSize());
        for (int i = idx; i < parent_page->GetSize() - 1; ++i) {
          parent_page->SetKeyAt(i, parent_page->KeyAt(i + 1));
          parent_page->SetValueAt(i, parent_page->ValueAt(i + 1));
        }
        parent_page->SetSize(parent_page->GetSize() - 1);
        delete_page_id = cur_page_id;
        bro_leaf_page->SetNextPageId(cur_leaf_page->GetNextPageId());
      }
    } else {
      auto cur_inter_page = cur_page_guard.template AsMut<InternalPage>();
      auto bro_inter_page = brother_page_guard.template AsMut<InternalPage>();
      if (idx == 0) {
        auto size = cur_inter_page->GetSize();
        cur_inter_page->SetKeyAt(size, parent_page->KeyAt(brother_page_idx));
        for (int i = 0; i < bro_inter_page->GetSize(); ++i) {
          if (i != 0) {
            cur_inter_page->SetKeyAt(size + i, bro_inter_page->KeyAt(i));
          }
          cur_inter_page->SetValueAt(size + i, bro_inter_page->ValueAt(i));
        }
        cur_inter_page->ChangeSizeBy(bro_inter_page->GetSize());
        for (int i = brother_page_idx; i < parent_page->GetSize() - 1; ++i) {
          parent_page->SetKeyAt(i, parent_page->KeyAt(i + 1));
          parent_page->SetValueAt(i, parent_page->ValueAt(i + 1));
        }
        parent_page->SetSize(parent_page->GetSize() - 1);
        delete_page_id = brother_page_id;
      } else {
        auto size = bro_inter_page->GetSize();
        bro_inter_page->SetKeyAt(size, parent_page->KeyAt(idx));
        for (int i = 0; i < cur_inter_page->GetSize(); ++i) {
          if (i != 0) {
            bro_inter_page->SetKeyAt(size + i, cur_inter_page->KeyAt(i));
          }
          bro_inter_page->SetValueAt(size + i, cur_inter_page->ValueAt(i));
        }
        bro_inter_page->ChangeSizeBy(cur_inter_page->GetSize());
        for (int i = idx; i < parent_page->GetSize() - 1; ++i) {
          parent_page->SetKeyAt(i, parent_page->KeyAt(i + 1));
          parent_page->SetValueAt(i, parent_page->ValueAt(i + 1));
        }
        parent_page->SetSize(parent_page->GetSize() - 1);
        delete_page_id = cur_page_id;
      }
    }
    if (delete_page_id == cur_page_id) {
      cur_page_guard.Drop();
    } else {
      brother_page_guard.Drop();
    }
    bpm_->DeletePage(delete_page_id);
    bool is_root = false;
    if (ctx.header_page_.has_value()) {
      is_root = (parent_page_guard.GetPageId() == ctx.header_page_->As<BPlusTreeHeaderPage>()->root_page_id_);
    }
    if (is_root) {
      if (parent_page->GetSize() == 1) {
        if (!ctx.header_page_.has_value()) {
          ctx.header_page_ = bpm_->WritePage(header_page_id_);
        }
        auto header_page = ctx.header_page_->AsMut<BPlusTreeHeaderPage>();
        header_page->root_page_id_ = parent_page->ValueAt(0);
        auto old_root_id = parent_page_guard.GetPageId();
        parent_page_guard.Drop();
        bpm_->DeletePage(old_root_id);
      }
    } else {
      if (parent_page->GetSize() < parent_page->GetMinSize()) {
        HandleUnderflow(ctx);
      }
    }
  }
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
