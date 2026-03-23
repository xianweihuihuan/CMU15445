//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// index_iterator.cpp
//
// Identification: src/storage/index/index_iterator.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

/**
 * index_iterator.cpp
 */
#include <cassert>

#include "storage/index/index_iterator.h"

namespace bustub {

/**
 * @note you can change the destructor/constructor method here
 * set your own input parameters
 */
FULL_INDEX_TEMPLATE_ARGUMENTS
INDEXITERATOR_TYPE::IndexIterator() = default;

FULL_INDEX_TEMPLATE_ARGUMENTS
INDEXITERATOR_TYPE::~IndexIterator() = default;  // NOLINT

FULL_INDEX_TEMPLATE_ARGUMENTS
auto INDEXITERATOR_TYPE::IsEnd() -> bool {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  return page_id_ == INVALID_PAGE_ID;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto INDEXITERATOR_TYPE::operator*() -> std::pair<const KeyType &, const ValueType &> {
  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  auto read_page = read_page_guard_.As<B_PLUS_TREE_LEAF_PAGE_TYPE>();
  current_pair_.first = read_page->KeyAt(index_);
  current_pair_.second = read_page->ValueAt(index_);
  return current_pair_;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
auto INDEXITERATOR_TYPE::operator++() -> INDEXITERATOR_TYPE & {  // UNIMPLEMENTED("TODO(P2): Add implementation.");
  auto read_page = read_page_guard_.As<B_PLUS_TREE_LEAF_PAGE_TYPE>();
  index_++;
  while (true) {
    while (index_ < read_page->GetSize() && read_page->IsInTombstones(index_)) {
      index_++;
    }
    if (index_ < read_page->GetSize()) {
      break;
    }
    page_id_t next_page_id = read_page->GetNextPageId();
    if (next_page_id == INVALID_PAGE_ID) {
      read_page_guard_.Drop();
      page_id_ = INVALID_PAGE_ID;
      break;
    }
    page_id_ = next_page_id;
    read_page_guard_ = bpm_->ReadPage(page_id_);
    read_page = read_page_guard_.As<B_PLUS_TREE_LEAF_PAGE_TYPE>();
    index_ = 0;
  }
  return *this;
}

FULL_INDEX_TEMPLATE_ARGUMENTS
INDEXITERATOR_TYPE::IndexIterator(std::shared_ptr<TracedBufferPoolManager> bpm, page_id_t page_id, int index,
                                  ReadPageGuard &&read_page_guard)
    : bpm_(std::move(bpm)), page_id_(page_id), index_(index), read_page_guard_(std::move(read_page_guard)) {}

FULL_INDEX_TEMPLATE_ARGUMENTS
INDEXITERATOR_TYPE::IndexIterator(page_id_t page_id, int index) : page_id_(page_id), index_(index) {}

template class IndexIterator<GenericKey<4>, RID, GenericComparator<4>>;

template class IndexIterator<GenericKey<8>, RID, GenericComparator<8>>;
template class IndexIterator<GenericKey<8>, RID, GenericComparator<8>, 3>;
template class IndexIterator<GenericKey<8>, RID, GenericComparator<8>, 2>;
template class IndexIterator<GenericKey<8>, RID, GenericComparator<8>, 1>;
template class IndexIterator<GenericKey<8>, RID, GenericComparator<8>, -1>;

template class IndexIterator<GenericKey<16>, RID, GenericComparator<16>>;

template class IndexIterator<GenericKey<32>, RID, GenericComparator<32>>;

template class IndexIterator<GenericKey<64>, RID, GenericComparator<64>>;

}  // namespace bustub
