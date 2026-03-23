//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// index_iterator.h
//
// Identification: src/include/storage/index/index_iterator.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

/**
 * index_iterator.h
 * For range scan of b+ tree
 */
#pragma once
#include <utility>
#include "buffer/traced_buffer_pool_manager.h"
#include "common/config.h"
#include "common/macros.h"
#include "storage/page/b_plus_tree_leaf_page.h"

namespace bustub {

#define INDEXITERATOR_TYPE IndexIterator<KeyType, ValueType, KeyComparator, NumTombs>
#define SHORT_INDEXITERATOR_TYPE IndexIterator<KeyType, ValueType, KeyComparator>

FULL_INDEX_TEMPLATE_ARGUMENTS_DEFN
class IndexIterator {
 public:
  // you may define your own constructor based on your member variables
  IndexIterator();
  ~IndexIterator();  // NOLINT

  IndexIterator(std::shared_ptr<TracedBufferPoolManager> bpm, page_id_t page_id, int index,
                ReadPageGuard &&read_page_guard);

  IndexIterator(page_id_t page_id, int index);

  auto IsEnd() -> bool;

  auto operator*() -> std::pair<const KeyType &, const ValueType &>;

  auto operator++() -> IndexIterator &;

  auto operator==(const IndexIterator &itr) const -> bool {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
    if (page_id_ == INVALID_PAGE_ID && itr.page_id_ == INVALID_PAGE_ID) {
      return true;
    }
    return (page_id_ == itr.page_id_ && index_ == itr.index_);
  }

  auto operator!=(const IndexIterator &itr) const -> bool {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
    return !(*this == itr);
  }

  auto Index() -> int { return index_; }
  IndexIterator(IndexIterator &&) = default;
  IndexIterator &operator=(IndexIterator &&) = default;

 private:
  std::shared_ptr<TracedBufferPoolManager> bpm_;
  page_id_t page_id_;
  int index_;
  ReadPageGuard read_page_guard_;
  std::pair<KeyType, ValueType> current_pair_;
};

}  // namespace bustub
