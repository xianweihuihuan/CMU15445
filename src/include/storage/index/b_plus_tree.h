//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// b_plus_tree.h
//
// Identification: src/include/storage/index/b_plus_tree.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

/**
 * b_plus_tree.h
 *
 * 简单 B+ 树数据结构的实现，其中内部页用于引导查找，
 * 叶子页存储实际数据。
 * (1) 仅支持唯一键
 * (2) 支持插入和删除操作
 * (3) 结构应能够动态扩展和收缩
 * (4) 实现用于范围扫描的索引迭代器
 */
#pragma once

#include <algorithm>
#include <deque>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <queue>
#include <shared_mutex>
#include <string>
#include <vector>

#include "common/config.h"
#include "common/macros.h"
#include "storage/index/index_iterator.h"
#include "storage/page/b_plus_tree_header_page.h"
#include "storage/page/b_plus_tree_internal_page.h"
#include "storage/page/b_plus_tree_leaf_page.h"
#include "storage/page/page_guard.h"

namespace bustub {

struct PrintableBPlusTree;

/**
 * @brief Context 类的定义
 *
 * 提示：该类用于帮助你跟踪正在修改或访问的页面
 */
class Context {
 public:
  // 在对 B+ 树执行插入/删除操作时，将头页面的写保护（write guard）存储在这里。
  // 当你需要释放所有锁时，记得释放（drop）头页面的 guard，并将其设置为 nullopt。
  std::optional<WritePageGuard> header_page_{std::nullopt};

  // 在此保存根页面 ID，以便更容易判断当前页面是否为根页面
  page_id_t root_page_id_{INVALID_PAGE_ID};

  // 在此存储你正在修改的页面的写保护（write guards）
  std::deque<WritePageGuard> write_set_;

  // 在获取值时你可能会用到这个，但不是必须的
  std::deque<ReadPageGuard> read_set_;

  auto IsRootPage(page_id_t page_id) -> bool { return page_id == root_page_id_; }
};

#define BPLUSTREE_TYPE BPlusTree<KeyType, ValueType, KeyComparator, NumTombs>

// 提供交互式 B+ 树 API 的主类
FULL_INDEX_TEMPLATE_ARGUMENTS_DEFN
class BPlusTree {
  using InternalPage = BPlusTreeInternalPage<KeyType, page_id_t, KeyComparator>;
  using LeafPage = BPlusTreeLeafPage<KeyType, ValueType, KeyComparator, NumTombs>;

 public:
  explicit BPlusTree(std::string name, page_id_t header_page_id, BufferPoolManager *buffer_pool_manager,
                     const KeyComparator &comparator, int leaf_max_size = LEAF_PAGE_SLOT_CNT,
                     int internal_max_size = INTERNAL_PAGE_SLOT_CNT);

  // 如果该 B+ 树中没有任何键值对，则返回 true
  auto IsEmpty() const -> bool;

  // 向该 B+ 树中插入一个键值对
  auto Insert(const KeyType &key, const ValueType &value) -> bool;

  // 从该 B+ 树中删除一个键及其对应的值
  void Remove(const KeyType &key);

  // 返回与给定键关联的值
  auto GetValue(const KeyType &key, std::vector<ValueType> *result) -> bool;

  // 返回根节点的页面 ID
  auto GetRootPageId() -> page_id_t;

  // Index iterator
  auto Begin() -> INDEXITERATOR_TYPE;

  auto End() -> INDEXITERATOR_TYPE;

  auto Begin(const KeyType &key) -> INDEXITERATOR_TYPE;

  void Print(BufferPoolManager *bpm);

  void Draw(BufferPoolManager *bpm, const std::filesystem::path &outf);

  auto DrawBPlusTree() -> std::string;

  // 从文件读取数据并逐条插入
  void InsertFromFile(const std::filesystem::path &file_name);

  // 从文件读取数据并逐条删除
  void RemoveFromFile(const std::filesystem::path &file_name);

  void BatchOpsFromFile(const std::filesystem::path &file_name);

  auto OptimisticCrabbing(Context &ctx, const KeyType &key, Operation op) -> bool;

  auto PessimisticCrabbing(Context &ctx, const KeyType &key, Operation op) -> bool;

  auto IsNodeSafe(const BPlusTreePage *node, Operation op) const -> bool;

  void HandleUnderflow(Context &ctx);

  void SimpleMerge(Context &ctx);

  // 不要将此类型更改为 BufferPoolManager！
  std::shared_ptr<TracedBufferPoolManager> bpm_;

 private:
  void ToGraph(page_id_t page_id, const BPlusTreePage *page, std::ofstream &out);

  void PrintTree(page_id_t page_id, const BPlusTreePage *page);

  auto ToPrintableBPlusTree(page_id_t root_id) -> PrintableBPlusTree;

  // member variable
  std::string index_name_;
  KeyComparator comparator_;
  std::vector<std::string> log;  // NOLINT
  int leaf_max_size_;
  int internal_max_size_;
  page_id_t header_page_id_;
};

/**
 * @brief for test only. PrintableBPlusTree is a printable B+ tree.
 * We first convert B+ tree into a printable B+ tree and the print it.
 */
struct PrintableBPlusTree {
  int size_;
  std::string keys_;
  std::vector<PrintableBPlusTree> children_;

  /**
   * @brief BFS traverse a printable B+ tree and print it into
   * into out_buf
   *
   * @param out_buf
   */
  void Print(std::ostream &out_buf) {
    std::vector<PrintableBPlusTree *> que = {this};
    while (!que.empty()) {
      std::vector<PrintableBPlusTree *> new_que;

      for (auto &t : que) {
        int padding = (t->size_ - t->keys_.size()) / 2;
        out_buf << std::string(padding, ' ');
        out_buf << t->keys_;
        out_buf << std::string(padding, ' ');

        for (auto &c : t->children_) {
          new_que.push_back(&c);
        }
      }
      out_buf << "\n";
      que = new_que;
    }
  }
};

}  // namespace bustub
