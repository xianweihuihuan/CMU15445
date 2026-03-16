// :bustub-keep-private:
//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// arc_replacer.cpp
//
// Identification: src/buffer/arc_replacer.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "buffer/arc_replacer.h"
#include <optional>
#include "common/config.h"

namespace bustub {

/**
 *
 * TODO(P1): 添加实现
 *
 * @brief 创建一个新的 ArcReplacer，其中各个列表初始化为空，目标大小为 0
 * @param num_frames ArcReplacer 需要缓存的最大帧数
 */
ArcReplacer::ArcReplacer(size_t num_frames) : replacer_size_(num_frames) {}

/**
 * TODO(P1): 添加实现
 *
 * @brief 执行 writeup 中描述的 Replace 操作。
 * 该操作会根据平衡策略，从 mfu_ 或 mru_ 中驱逐一个条目，
 * 并将其移动到对应的 ghost list 中。
 *
 * 如果你想参考原始的 ARC 论文，请注意我们的实现做了两个修改：
 *
 * 1. 当 mru_ 的大小等于目标大小时，在决定从哪个列表驱逐时，
 *    我们不会像论文中那样检查最后一次访问情况。
 *    这是可以接受的，因为论文中说明该决策本身是可以任意选择的。
 *
 * 2. 不可驱逐（not evictable）的条目会被跳过。
 *    如果目标列表（mru_ / mfu_）中的所有条目都被 pin 住，
 *    我们会尝试从另一个列表（mfu_ / mru_）中选择牺牲者，
 *    并将其移动到对应的 ghost list（mfu_ghost_ / mru_ghost_）。
 *
 * @return 被驱逐 frame 的 id，如果无法驱逐则返回 std::nullopt
 */
auto ArcReplacer::Evict() -> std::optional<frame_id_t> {
  std::scoped_lock<std::mutex> lock(latch_);
  if (curr_size_ == 0) {
    return std::nullopt;
  }

  auto try_evict_from = [&](std::list<frame_id_t> &list, bool to_mru_ghost) -> std::optional<frame_id_t> {
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
      frame_id_t fid = *it;
      auto ait = alive_map_.find(fid);
      if (ait != alive_map_.end() && ait->second->evictable_) {
        auto status = ait->second;
        list.erase(status->frame_idx_);  // 从存活 list 移除

        if (to_mru_ghost) {
          mru_ghost_.emplace_front(status->page_id_);
          status->arc_status_ = ArcStatus::MRU_GHOST;
          status->ghost_page_idx_ = mru_ghost_.begin();
        } else {
          mfu_ghost_.emplace_front(status->page_id_);
          status->arc_status_ = ArcStatus::MFU_GHOST;
          status->ghost_page_idx_ = mfu_ghost_.begin();
        }

        ghost_map_[status->page_id_] = status;
        alive_map_.erase(fid);
        curr_size_--;
        return fid;
      }
    }
    return std::nullopt;
  };

  // 2. 按照 ARC 优先级策略执行
  std::optional<frame_id_t> victim;
  if (mru_.size() >= mru_target_size_) {
    victim = try_evict_from(mru_, true);  // 优先踢 MRU
    if (!victim) {
      victim = try_evict_from(mfu_, false);  // 找不到再踢 MFU
    }
  } else {
    victim = try_evict_from(mfu_, false);  // 优先踢 MFU
    if (!victim) {
      victim = try_evict_from(mru_, true);  // 找不到再踢 MRU
    }
  }
  return victim;
}

/**
 * TODO(P1): 添加实现
 *
 * @brief 记录一次对某个 frame 的访问，并相应地调整 ARC 的内部记录：
 * 如果该页面已经存在于任意列表中，则将其移动到 mfu_ 的头部；
 * 如果不存在于任何列表中，则将其插入到 mru_ 的头部。
 *
 * 执行原始论文中描述的所有操作（除了 REPLACE），
 * REPLACE 的部分由 `Evict()` 负责处理。
 *
 * 需要考虑以下四种情况，并分别处理：
 * 1. 访问命中 mru_ 或 mfu_
 * 2/3. 访问命中 mru_ghost_ / mfu_ghost_
 * 4. 访问未命中任何列表
 *
 * 该函数负责对四个列表进行所有必要的修改，
 * 为 `Evict()` 做准备，使其只需找到一个 victim 并将其驱逐到 ghost 列表中即可。
 *
 * 注意：frame_id 用作仍然存活页面（alive pages）的标识符，
 * 而 page_id 用作 ghost 页面（已经被驱逐的页面）的标识符，
 * 因为 page_id 在页面被驱逐后仍然是该页面的唯一标识。
 * 对于存活页面来说使用 page_id 其实也可以，因为二者是一一对应的，
 * 但使用 frame_id 会更加直观。
 *
 * @param frame_id 接收到新访问的 frame 的 id
 * @param page_id 映射到该 frame 的 page 的 id
 * @param access_type 本次访问的类型（该参数仅在 leaderboard 测试中需要）
 */
void ArcReplacer::RecordAccess(frame_id_t frame_id, page_id_t page_id, [[maybe_unused]] AccessType access_type) {
  std::scoped_lock<std::mutex> lock(latch_);
  auto ait = alive_map_.find(frame_id);
  if (ait != alive_map_.end()) {
    auto idx = ait->second->frame_idx_;
    if (ait->second->arc_status_ == ArcStatus::MRU) {
      mru_.erase(idx);
    } else if (ait->second->arc_status_ == ArcStatus::MFU) {
      mfu_.erase(idx);
    }
    mfu_.emplace_front(frame_id);
    ait->second->arc_status_ = ArcStatus::MFU;
    ait->second->frame_idx_ = mfu_.begin();
    return;
  }
  auto git = ghost_map_.find(page_id);
  if (git != ghost_map_.end()) {
    auto idx = git->second->ghost_page_idx_;
    if (git->second->arc_status_ == ArcStatus::MRU_GHOST) {
      size_t delta_1 = (mru_ghost_.size() >= mfu_ghost_.size()) ? 1 : (mfu_ghost_.size() / mru_ghost_.size());
      mru_target_size_ = std::min(replacer_size_, mru_target_size_ + delta_1);
      mru_ghost_.erase(idx);
    }
    if (git->second->arc_status_ == ArcStatus::MFU_GHOST) {
      size_t delta_2 = (mfu_ghost_.size() >= mru_ghost_.size()) ? 1 : (mru_ghost_.size() / mfu_ghost_.size());
      mru_target_size_ = (mru_target_size_ > delta_2) ? mru_target_size_ - delta_2 : 0;
      mfu_ghost_.erase(idx);
    }
    mfu_.emplace_front(frame_id);
    git->second->arc_status_ = ArcStatus::MFU;
    git->second->frame_idx_ = mfu_.begin();
    git->second->frame_id_ = frame_id;
    git->second->evictable_ = false;
    alive_map_[frame_id] = git->second;
    ghost_map_.erase(git);
    return;
  }
  if (mru_.size() + mru_ghost_.size() >= replacer_size_) {
    if (!mru_ghost_.empty()) {
      ghost_map_.erase(mru_ghost_.back());
      mru_ghost_.pop_back();
    }
  } else if (mru_.size() + mfu_.size() + mru_ghost_.size() + mfu_ghost_.size() >= 2 * replacer_size_) {
    if (!mfu_ghost_.empty()) {
      ghost_map_.erase(mfu_ghost_.back());
      mfu_ghost_.pop_back();
    }
  }
  mru_.emplace_front(frame_id);
  auto status = std::make_shared<FrameStatus>(page_id, frame_id, false, ArcStatus::MRU);
  status->frame_idx_ = mru_.begin();
  alive_map_[frame_id] = status;
}

/**
 * TODO(P1): 添加实现
 *
 * @brief 切换一个 frame 的状态，使其变为“可驱逐（evictable）”或“不可驱逐（non-evictable）”。
 * 该函数同时负责维护 replacer 的 size。
 * 注意：size 等于当前可驱逐（evictable）条目的数量。
 *
 * 如果某个 frame 之前是 evictable，现在被设置为 non-evictable，
 * 那么 size 应该减一。
 *
 * 如果某个 frame 之前是 non-evictable，现在被设置为 evictable，
 * 那么 size 应该加一。
 *
 * 如果 frame id 是非法的，应抛出异常或终止程序。
 *
 * 在其他情况下（例如状态没有变化），该函数应直接返回，
 * 不修改任何内容。
 *
 * @param frame_id 要修改 evictable 状态的 frame 的 id
 * @param set_evictable 指定该 frame 是否应当被设置为 evictable
 */
void ArcReplacer::SetEvictable(frame_id_t frame_id, bool set_evictable) {
  std::scoped_lock<std::mutex> lock(latch_);
  auto it = alive_map_.find(frame_id);
  if (it != alive_map_.end()) {
    if (set_evictable && !it->second->evictable_) {
      curr_size_++;
    } else if (!set_evictable && it->second->evictable_) {
      curr_size_--;
    }
    it->second->evictable_ = set_evictable;
  }
}

/**
 * TODO(P1): 添加实现
 *
 * @brief 从 replacer 中移除一个可驱逐（evictable）的 frame。
 * 如果移除成功，此函数还应当将 replacer 的 size 减一。
 *
 * 注意，这与驱逐（evict）一个 frame 不同。驱逐操作总是移除
 * 由 ARC 算法决定的那个 frame。
 *
 * 如果在一个不可驱逐（non-evictable）的 frame 上调用 Remove，
 * 应抛出异常或终止进程。
 *
 * 如果指定的 frame 未找到，则直接从该函数返回。
 *
 * @param frame_id 要移除的 frame 的 id
 */
void ArcReplacer::Remove(frame_id_t frame_id) {
  std::scoped_lock<std::mutex> lock(latch_);
  auto it = alive_map_.find(frame_id);
  if (it != alive_map_.end()) {
    if (!it->second->evictable_) {
      throw("This frame can't be removed");
    }
    auto idx = it->second->frame_idx_;
    if (it->second->arc_status_ == ArcStatus::MRU) {
      mru_.erase(idx);

    } else if (it->second->arc_status_ == ArcStatus::MFU) {
      mfu_.erase(idx);
    }
    curr_size_--;
    alive_map_.erase(it);
  }
}

/**
 * TODO(P1): 添加实现
 *
 * @brief 返回 replacer 的大小，即当前可驱逐（evictable）frame 的数量。
 *
 * @return size_t
 */
auto ArcReplacer::Size() -> size_t { return curr_size_; }

}  // namespace bustub
