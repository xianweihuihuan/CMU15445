
//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// arc_replacer.h
//
// Identification: src/include/buffer/arc_replacer.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <list>
#include <memory>
#include <mutex>  // NOLINT
#include <optional>
#include <unordered_map>

#include "common/config.h"
#include "common/macros.h"

namespace bustub {

enum class AccessType { Unknown = 0, Lookup, Scan, Index };

// 节点所在位置
enum class ArcStatus { MRU, MFU, MRU_GHOST, MFU_GHOST };

// TODO(student): You can modify or remove this struct as you like.
// 描述帧的状态
struct FrameStatus {
  page_id_t page_id_;                              // 页id
  frame_id_t frame_id_;                            // 帧id
  bool evictable_;                                 // 是否可以被换出
  std::list<frame_id_t>::iterator frame_idx_;      // 帧索引
  std::list<page_id_t>::iterator ghost_page_idx_;  // 幽灵索引
  ArcStatus arc_status_;                           // arc状态
  FrameStatus(page_id_t pid, frame_id_t fid, bool ev, ArcStatus st)
      : page_id_(pid), frame_id_(fid), evictable_(ev), arc_status_(st) {}
};

/**
 * ArcReplacer implements the ARC replacement policy.
 */
class ArcReplacer {
 public:
  explicit ArcReplacer(size_t num_frames);

  DISALLOW_COPY_AND_MOVE(ArcReplacer);

  /**
   * TODO(P1): Add implementation
   *
   * @brief Destroys the LRUReplacer.
   */
  ~ArcReplacer() = default;
  // 获得一个可以被换出的帧id
  auto Evict() -> std::optional<frame_id_t>;
  // 更新帧的状态
  void RecordAccess(frame_id_t frame_id, page_id_t page_id, AccessType access_type = AccessType::Unknown);
  // 设置是否可以被换出
  void SetEvictable(frame_id_t frame_id, bool set_evictable);
  // 删除对应帧的记录
  void Remove(frame_id_t frame_id);
  // 获取可被换出的帧的数量
  auto Size() -> size_t;

 private:
  // TODO(student): implement me! You can replace or remove these member variables as you like.
  std::list<frame_id_t> mru_;       // 最近数据
  std::list<frame_id_t> mfu_;       // 最近数据幽灵
  std::list<page_id_t> mru_ghost_;  // 热点数据
  std::list<page_id_t> mfu_ghost_;  // 热点数据幽灵

  /* record entries in mru_ and mfu_
   * this uses frame_id_t to guarantee no duplicate records for the same
   * frame when they are alive */
  std::unordered_map<frame_id_t, std::shared_ptr<FrameStatus>> alive_map_;
  /* record entries in mru_ghost_ and mfu_ghost_
   * this uses page_id_t but not frame_id_t because page_id is the unique
   * identifier in ghost lists */
  std::unordered_map<page_id_t, std::shared_ptr<FrameStatus>> ghost_map_;

  /* alive, evictable entries count */
  [[maybe_unused]] size_t curr_size_{0};
  /* p as in original paper */
  [[maybe_unused]] size_t mru_target_size_{0};
  /* c as in original paper */
  [[maybe_unused]] size_t replacer_size_;
  std::mutex latch_;

  // TODO(student): You can add member variables / functions as you like.
};

}  // namespace bustub
