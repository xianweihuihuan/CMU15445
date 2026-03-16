//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// page_guard.cpp
//
// Identification: src/storage/page/page_guard.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "storage/page/page_guard.h"
#include <memory>
#include "buffer/arc_replacer.h"
#include "common/macros.h"

namespace bustub {

/**
 * @brief 用于创建有效 RAII `ReadPageGuard` 的唯一构造函数。
 *
 * 注意：只有缓冲池管理器（BufferPoolManager）被允许调用这个构造函数。
 *
 * TODO(P1)：添加实现。
 *
 * @param page_id 我们想要读取的页面的页面 ID。
 * @param frame 指向保存我们要保护的页面的 frame 的 shared_ptr。
 * @param replacer 指向缓冲池管理器的 replacer 的 shared_ptr。
 * @param bpm_latch 指向缓冲池管理器的 latch 的 shared_ptr。
 * @param disk_scheduler 指向缓冲池管理器的磁盘调度器（disk scheduler）的 shared_ptr。
 */
ReadPageGuard::ReadPageGuard(page_id_t page_id, std::shared_ptr<FrameHeader> frame,
                             std::shared_ptr<ArcReplacer> replacer, std::shared_ptr<std::mutex> bpm_latch,
                             std::shared_ptr<DiskScheduler> disk_scheduler)
    : page_id_(page_id),
      frame_(std::move(frame)),
      replacer_(std::move(replacer)),
      bpm_latch_(std::move(bpm_latch)),
      disk_scheduler_(std::move(disk_scheduler)),
      is_valid_(true) {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
}

/**
 * @brief `ReadPageGuard` 的移动构造函数。
 *
 * ### 实现说明
 *
 * 如果你对移动语义不熟悉，请先查阅相关学习资料。网上有很多优质资源（包括文章、Microsoft 教程、YouTube
 * 视频）可以深入理解移动语义。
 *
 * 在实现时务必将另一个 guard 标记为无效；否则可能会出现双重释放（double free）的问题！
 * 对两个对象来说，**至少需要更新 5 个字段**。
 *
 * TODO(P1)：添加实现。
 *
 * @param that 另一个 page guard 对象。
 */
ReadPageGuard::ReadPageGuard(ReadPageGuard &&that) noexcept { *this = std::move(that); }

/**
 * @brief `ReadPageGuard` 的移动赋值运算符。
 *
 * ### 实现说明
 *
 * 如果你对移动语义不熟悉，请先查阅相关学习资料。网上有很多优质资源（包括文章、Microsoft 教程、YouTube
 * 视频）可以深入理解移动语义。
 *
 * 在实现时务必将另一个 guard 标记为无效；否则可能会出现双重释放（double free）的问题！
 * 对两个对象来说，**至少需要更新 5 个字段**，并且对于当前对象，确保释放它可能持有的任何资源。
 *
 * TODO(P1)：添加实现。
 *
 * @param that 另一个 page guard 对象。
 * @return ReadPageGuard& 返回新的有效 `ReadPageGuard`。
 */
auto ReadPageGuard::operator=(ReadPageGuard &&that) noexcept -> ReadPageGuard & {
  if (this == &that) {
    return *this;
  }
  Drop();
  page_id_ = that.page_id_;
  is_valid_ = that.is_valid_;

  frame_ = std::move(that.frame_);
  replacer_ = std::move(that.replacer_);
  bpm_latch_ = std::move(that.bpm_latch_);
  disk_scheduler_ = std::move(that.disk_scheduler_);
  that.is_valid_ = false;
  return *this;
}

/**
 * @brief 获取该 guard 所保护的页面的页面 ID。
 */
auto ReadPageGuard::GetPageId() const -> page_id_t {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid read guard");
  return page_id_;
}

/**
 * @brief 获取一个指向该 guard 所保护的数据页的 `const` 指针。
 */
auto ReadPageGuard::GetData() const -> const char * {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid read guard");
  return frame_->GetData();
}

/**
 * @brief 返回该页面是否为脏页（已被修改但尚未写回磁盘）。
 */
auto ReadPageGuard::IsDirty() const -> bool {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid read guard");
  return frame_->is_dirty_;
}

/**
 * @brief 将该页面的数据安全地刷新（flush）到磁盘。
 *
 * TODO(P1)：添加实现。
 */
void ReadPageGuard::Flush() {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  if (!is_valid_) {
    return;
  }
  if (frame_->is_dirty_) {
    std::promise<bool> promise;
    std::future<bool> future = promise.get_future();
    DiskRequest dq;
    dq.is_write_ = true;
    dq.data_ = frame_->GetDataMut();
    dq.page_id_ = page_id_;
    dq.callback_ = std::move(promise);
    std::vector<DiskRequest> vdq;
    vdq.push_back(std::move(dq));
    disk_scheduler_->Schedule(vdq);

    future.get();
    frame_->is_dirty_ = false;
  }
}

/**
 * @brief 手动释放一个有效 `ReadPageGuard` 的资源。如果该 guard 是无效的，则此函数什么也不做。
 *
 * ### 实现说明
 *
 * 确保不要出现双重释放（double free）！同时，要非常仔细地考虑你拥有的资源以及释放它们的顺序。
 * 如果顺序错误，很可能会导致后续的 Gradescope 测试失败。
 * 在某些特定场景下，你可能还需要获取缓冲池管理器（BufferPoolManager）的 latch。
 *
 * TODO(P1)：添加实现。
 */
void ReadPageGuard::Drop() {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  if (!is_valid_) {
    return;
  }
  frame_->RUnlock();
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  if (--frame_->pin_count_ == 0) {
    replacer_->SetEvictable(frame_->frame_id_, true);
  }
  is_valid_ = false;
}

/** @brief `ReadPageGuard` 的析构函数。该析构函数仅调用 `Drop()`。 */
ReadPageGuard::~ReadPageGuard() { Drop(); }

/**********************************************************************************************************************/
/**********************************************************************************************************************/
/**********************************************************************************************************************/

/**
 * @brief The only constructor for an RAII `WritePageGuard` that creates a valid guard.
 *
 * Note that only the buffer pool manager is allowed to call this constructor.
 *
 * TODO(P1): Add implementation.
 *
 * @param page_id The page ID of the page we want to write to.
 * @param frame A shared pointer to the frame that holds the page we want to protect.
 * @param replacer A shared pointer to the buffer pool manager's replacer.
 * @param bpm_latch A shared pointer to the buffer pool manager's latch.
 * @param disk_scheduler A shared pointer to the buffer pool manager's disk scheduler.
 */
WritePageGuard::WritePageGuard(page_id_t page_id, std::shared_ptr<FrameHeader> frame,
                               std::shared_ptr<ArcReplacer> replacer, std::shared_ptr<std::mutex> bpm_latch,
                               std::shared_ptr<DiskScheduler> disk_scheduler)
    : page_id_(page_id),
      frame_(std::move(frame)),
      replacer_(std::move(replacer)),
      bpm_latch_(std::move(bpm_latch)),
      disk_scheduler_(std::move(disk_scheduler)),
      is_valid_(true) {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
}

/**
 * @brief The move constructor for `WritePageGuard`.
 *
 * ### Implementation
 *
 * If you are unfamiliar with move semantics, please familiarize yourself with learning materials online. There are many
 * great resources (including articles, Microsoft tutorials, YouTube videos) that explain this in depth.
 *
 * Make sure you invalidate the other guard; otherwise, you might run into double free problems! For both objects, you
 * need to update _at least_ 5 fields each.
 *
 * TODO(P1): Add implementation.
 *
 * @param that The other page guard.
 */
WritePageGuard::WritePageGuard(WritePageGuard &&that) noexcept { *this = std::move(that); }

/**
 * @brief The move assignment operator for `WritePageGuard`.
 *
 * ### Implementation
 *
 * If you are unfamiliar with move semantics, please familiarize yourself with learning materials online. There are many
 * great resources (including articles, Microsoft tutorials, YouTube videos) that explain this in depth.
 *
 * Make sure you invalidate the other guard; otherwise, you might run into double free problems! For both objects, you
 * need to update _at least_ 5 fields each, and for the current object, make sure you release any resources it might be
 * holding on to.
 *
 * TODO(P1): Add implementation.
 *
 * @param that The other page guard.
 * @return WritePageGuard& The newly valid `WritePageGuard`.
 */
auto WritePageGuard::operator=(WritePageGuard &&that) noexcept -> WritePageGuard & {
  if (this == &that) {
    return *this;
  }
  Drop();
  page_id_ = that.page_id_;
  is_valid_ = that.is_valid_;

  frame_ = std::move(that.frame_);
  replacer_ = std::move(that.replacer_);
  bpm_latch_ = std::move(that.bpm_latch_);
  disk_scheduler_ = std::move(that.disk_scheduler_);
  that.is_valid_ = false;
  return *this;
}

/**
 * @brief Gets the page ID of the page this guard is protecting.
 */
auto WritePageGuard::GetPageId() const -> page_id_t {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid write guard");
  return page_id_;
}

/**
 * @brief Gets a `const` pointer to the page of data this guard is protecting.
 */
auto WritePageGuard::GetData() const -> const char * {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid write guard");
  return frame_->GetData();
}

/**
 * @brief Gets a mutable pointer to the page of data this guard is protecting.
 */
auto WritePageGuard::GetDataMut() -> char * {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid write guard");
  return frame_->GetDataMut();
}

/**
 * @brief Returns whether the page is dirty (modified but not flushed to the disk).
 */
auto WritePageGuard::IsDirty() const -> bool {
  BUSTUB_ENSURE(is_valid_, "tried to use an invalid write guard");
  return frame_->is_dirty_;
}

/**
 * @brief Flushes this page's data safely to disk.
 *
 * TODO(P1): Add implementation.
 */
void WritePageGuard::Flush() {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  if (!is_valid_) {
    return;
  }
  if (frame_->is_dirty_) {
    std::promise<bool> promise;
    std::future<bool> future = promise.get_future();
    DiskRequest dq;
    dq.is_write_ = true;
    dq.data_ = frame_->GetDataMut();
    dq.page_id_ = page_id_;
    dq.callback_ = std::move(promise);
    std::vector<DiskRequest> vdq;
    vdq.push_back(std::move(dq));
    disk_scheduler_->Schedule(vdq);

    future.get();
    frame_->is_dirty_ = false;
  }
}

/**
 * @brief Manually drops a valid `WritePageGuard`'s data. If this guard is invalid, this function does nothing.
 *
 * ### Implementation
 *
 * Make sure you don't double free! Also, think **very** **VERY** carefully about what resources you own and the order
 * in which you release those resources. If you get the ordering wrong, you will very likely fail one of the later
 * Gradescope tests. You may also want to take the buffer pool manager's latch in a very specific scenario...
 *
 * TODO(P1): Add implementation.
 */
void WritePageGuard::Drop() {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  if (!is_valid_) {
    return;
  }
  frame_->WUnlock();
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  if (--frame_->pin_count_ == 0) {
    replacer_->SetEvictable(frame_->frame_id_, true);
  }
  is_valid_ = false;
}

/** @brief The destructor for `WritePageGuard`. This destructor simply calls `Drop()`. */
WritePageGuard::~WritePageGuard() { Drop(); }

}  // namespace bustub
