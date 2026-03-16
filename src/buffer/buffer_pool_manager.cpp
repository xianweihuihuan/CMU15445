//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// buffer_pool_manager.cpp
//
// Identification: src/buffer/buffer_pool_manager.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "buffer/buffer_pool_manager.h"
#include "buffer/arc_replacer.h"
#include "common/config.h"
#include "common/macros.h"

namespace bustub {

/**
 * @brief `FrameHeader` 的构造函数，将所有字段初始化为默认值。
 *
 * 更多信息请参考 "buffer/buffer_pool_manager.h" 中关于 `FrameHeader` 的文档。
 *
 * @param frame_id 我们要为其创建 header 的 frame 的 ID / 索引。
 */
FrameHeader::FrameHeader(frame_id_t frame_id) : frame_id_(frame_id), data_(BUSTUB_PAGE_SIZE, 0) { Reset(); }

FrameHeader::FrameHeader(frame_id_t frame_id, page_id_t page_id)
    : frame_id_(frame_id), page_id_(page_id), data_(BUSTUB_PAGE_SIZE, 0) {
  Reset();
}
/**
 * @brief 获取 frame 中数据的原始 const 指针。
 *
 * @return const char* 指向该 frame 存储的不可修改数据的指针。
 */
auto FrameHeader::GetData() const -> const char * { return data_.data(); }

/**
 * @brief 获取 frame 中数据的原始可修改指针。
 *
 * @return char* 指向该 frame 存储的可修改数据的指针。
 */
auto FrameHeader::GetDataMut() -> char * { return data_.data(); }

/**
 * @brief 重置一个 `FrameHeader` 的成员字段。
 *
 * 将 frame 的元信息恢复到初始状态，例如：
 * - pin_count_ = 0
 * - is_dirty_ = false
 * - page_id_ = INVALID_PAGE_ID
 * - data_ 清空或置零
 *
 * 这个操作通常在 frame 被回收或重新分配时使用。
 */
void FrameHeader::Reset() {
  std::fill(data_.begin(), data_.end(), 0);
  pin_count_.store(0);
  is_dirty_ = false;
  page_id_ = INVALID_FRAME_ID;
}

/**
 * @brief 创建一个新的 `BufferPoolManager` 实例并初始化所有字段。
 *
 * 更多信息请参考 "buffer/buffer_pool_manager.h" 中关于 `BufferPoolManager` 的文档。
 *
 * ### 实现说明
 *
 * 我们已经为你提供了构造函数的实现，这个实现与参考解法一致。
 * 如果你有自己的实现需求，可以修改这里的内容。
 *
 * 需要注意：如果偏离参考实现太远，将很难获得帮助。
 * 我们的建议是：先使用提供的“stepping stones”实现 buffer pool manager，
 * 确保所有 Gradescope 测试通过之后，再尝试更有趣的优化。
 *
 * @param num_frames 缓冲池的帧数量。
 * @param disk_manager 磁盘管理器实例。
 * @param log_manager 日志管理器实例。P1 中请忽略。
 */
BufferPoolManager::BufferPoolManager(size_t num_frames, DiskManager *disk_manager, LogManager *log_manager)
    : num_frames_(num_frames),
      next_page_id_(0),
      bpm_latch_(std::make_shared<std::mutex>()),
      replacer_(std::make_shared<ArcReplacer>(num_frames)),
      disk_scheduler_(std::make_shared<DiskScheduler>(disk_manager)),
      log_manager_(log_manager) {
  // Not strictly necessary...
  std::scoped_lock latch(*bpm_latch_);

  // 初始化单调递增计数器（monotonically increasing counter）为 0。
  next_page_id_.store(0);

  // 预先分配所有内存中的 frames。.
  frames_.reserve(num_frames_);

  // 页表（page table）应该正好有 `num_frames_` 个槽（slots），
  // 对应缓冲池中正好 `num_frames_` 个 frame。
  page_table_.reserve(num_frames_);

  // 初始化所有的 frame header，并将空闲 frame 列表（free list）填充所有可能的 frame ID
  // （因为在初始化时，所有 frame 都是空闲的）。
  for (size_t i = 0; i < num_frames_; i++) {
    frames_.push_back(std::make_shared<FrameHeader>(i));
    free_frames_.push_back(static_cast<int>(i));
  }
}

/**
 * @brief 析构 `BufferPoolManager`，释放缓冲池使用的所有内存。
 */
BufferPoolManager::~BufferPoolManager() = default;

/**
 * @brief 返回该缓冲池管理的 frame 数量。
 */
auto BufferPoolManager::Size() const -> size_t { return num_frames_; }

/**
 * @brief 在磁盘上分配一个新页面。
 *
 * ### 实现说明
 *
 * 你需要维护一个线程安全的、单调递增的计数器，通常使用 `std::atomic<page_id_t>` 实现。
 * 更多信息请参考 [C++ 原子操作文档](https://en.cppreference.com/w/cpp/atomic/atomic)。
 *
 * TODO(P1)：添加具体实现。
 *
 * @return 新分配页面的 page ID。
 */
auto BufferPoolManager::NewPage() -> page_id_t {
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  page_id_t pid;
  frame_id_t fid;
  if (!free_frames_.empty()) {
    fid = free_frames_.front();
    free_frames_.pop_front();
  } else {
    auto dfid = replacer_->Evict();
    if (!dfid.has_value()) {
      return INVALID_PAGE_ID;
    }
    fid = dfid.value();
    page_table_.erase(frames_[fid]->page_id_);
    if (frames_[fid]->is_dirty_) {
      SyncWrite(fid);
    }
    frames_[fid]->Reset();
  }
  pid = next_page_id_++;
  auto frame = frames_[fid];
  frame->pin_count_ = 0;
  frame->page_id_ = pid;
  frame->is_dirty_ = false;
  page_table_[pid] = fid;
  replacer_->RecordAccess(fid, pid);
  replacer_->SetEvictable(fid, true);
  return pid;
}

void BufferPoolManager::SyncWrite(frame_id_t fid) {
  std::promise<bool> promise;
  std::future<bool> future = promise.get_future();
  DiskRequest dq;
  dq.is_write_ = true;
  dq.data_ = frames_[fid]->GetDataMut();
  dq.page_id_ = frames_[fid]->page_id_;
  dq.callback_ = std::move(promise);
  std::vector<DiskRequest> vdq;
  vdq.push_back(std::move(dq));
  disk_scheduler_->Schedule(vdq);
  future.get();
}

void BufferPoolManager::SyncRead(frame_id_t fid) {
  std::promise<bool> promise;
  std::future<bool> future = promise.get_future();
  DiskRequest dq;
  dq.is_write_ = false;
  dq.data_ = frames_[fid]->GetDataMut();
  dq.page_id_ = frames_[fid]->page_id_;
  dq.callback_ = std::move(promise);
  std::vector<DiskRequest> vdq;
  vdq.push_back(std::move(dq));
  disk_scheduler_->Schedule(vdq);
  future.get();
}

/**
 * @brief 从数据库中删除一个页面（同时从磁盘和内存中移除）。
 *
 * 如果该页面在 buffer pool 中仍然被 pin 住，则该函数什么也不做并返回 `false`。
 * 否则，该函数会从磁盘和内存中删除该页面（如果它仍然在 buffer pool 中），并返回 `true`。
 *
 * ### 实现说明
 *
 * 请考虑一个页面或其元数据可能存在的所有位置，并以此为指导实现该函数。
 * 你很可能需要在实现 `CheckedReadPage` 和 `CheckedWritePage` 之后再实现这个函数。
 *
 * 你应该调用 disk scheduler 中的 `DeallocatePage` 来释放该页面，使磁盘空间可以被新的页面重新使用。
 *
 * TODO(P1)：补充实现。
 *
 * @param page_id 我们想要删除的页面的 page ID。
 * @return 如果页面存在但无法删除，则返回 `false`；
 *         如果页面不存在或删除成功，则返回 `true`。
 */
auto BufferPoolManager::DeletePage(page_id_t page_id) -> bool {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  auto it = page_table_.find(page_id);
  if (it != page_table_.end()) {
    auto fid = it->second;
    auto frame = frames_[fid];
    if (frame->pin_count_ != 0) {
      return false;
    }
    page_table_.erase(it);
    frame->Reset();
    replacer_->Remove(fid);
    free_frames_.emplace_back(fid);
  }
  disk_scheduler_->DeallocatePage(page_id);
  return true;
}

/**
 * @brief 获取某个页面的写锁保护（WritePageGuard，可选）。用户可以根据需要指定 `AccessType`。
 *
 * 如果无法将该页面加载到内存中，则该函数会返回 `std::nullopt`。
 *
 * 页面数据只能通过 page guard 访问。使用 BufferPoolManager 的用户必须根据访问模式获取
 * `ReadPageGuard` 或 `WritePageGuard`，从而保证所有数据访问都是线程安全的。
 *
 * 对于同一个页面，同时只能存在一个 `WritePageGuard`。这意味着该线程拥有对页面数据的
 * 独占访问权，可以随意修改页面内容。如果用户希望多个线程同时读取页面，
 * 则必须通过 `CheckedReadPage` 获取 `ReadPageGuard`。
 *
 * ### 实现说明
 *
 * 你需要处理三种主要情况。前两种相对简单：
 * 1. 内存中还有充足的空闲 frame。
 * 2. 页面已经在 buffer pool 中，因此不需要额外的 I/O。
 *
 * 第三种情况最复杂：当没有容易获得的可用内存时。
 * BufferPool 需要使用你之前实现的替换算法，从现有 frame 中选择一个候选 frame 进行驱逐。
 *
 * 一旦 buffer pool 找到需要驱逐的 frame，为了将目标页面加载到该 frame 中，
 * 可能需要执行若干磁盘 I/O 操作。
 *
 * 该函数与 `CheckedReadPage` 可能会有大量共享代码，因此实现辅助函数可能会很有帮助。
 *
 * 这两个函数是本项目的核心，因此我们不会提供更多提示。祝你好运！
 *
 * TODO(P1)：补充实现。
 *
 * @param page_id 我们要写入的页面 ID。
 * @param access_type 页面访问类型。
 * @return std::optional<WritePageGuard>
 *         如果没有可用 frame（内存耗尽）则返回 `std::nullopt`；
 *         否则返回 `WritePageGuard`，保证对该页面数据的独占且可修改访问。
 */
auto BufferPoolManager::CheckedWritePage(page_id_t page_id, AccessType access_type) -> std::optional<WritePageGuard> {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  std::shared_ptr<FrameHeader> frame;
  {
    std::scoped_lock<std::mutex> lock(*bpm_latch_);
    auto it = page_table_.find(page_id);
    if (it != page_table_.end()) {
      frame = frames_[it->second];
      frame->is_dirty_ = true;
      frame->pin_count_++;
      replacer_->RecordAccess(it->second, page_id, access_type);
      replacer_->SetEvictable(it->second, false);
    } else {
      if (!free_frames_.empty()) {
        auto fid = free_frames_.front();
        free_frames_.pop_front();
        frame = frames_[fid];
        frame->page_id_ = page_id;
        frame->is_dirty_ = true;
        frame->pin_count_ = 1;
        page_table_[page_id] = fid;
        SyncRead(fid);
        replacer_->RecordAccess(fid, page_id, access_type);
        replacer_->SetEvictable(fid, false);
      } else {
        auto dfid = replacer_->Evict();
        if (!dfid.has_value()) {
          return std::nullopt;
        }
        auto fid = dfid.value();
        auto pid = frames_[fid]->page_id_;
        frame = frames_[fid];
        if (frames_[fid]->is_dirty_) {
          SyncWrite(fid);
        }
        frame->Reset();
        page_table_.erase(pid);
        page_table_[page_id] = fid;
        frame->page_id_ = page_id;
        frame->is_dirty_ = true;
        frame->pin_count_ = 1;
        SyncRead(fid);
        replacer_->RecordAccess(fid, page_id, access_type);
        replacer_->SetEvictable(fid, false);
      }
    }
  }
  frame->WLock();
  return WritePageGuard(page_id, frame, replacer_, bpm_latch_, disk_scheduler_);
}

/**
 * @brief Acquires an optional read-locked guard over a page of data. The user can specify an `AccessType` if needed.
 *
 * If it is not possible to bring the page of data into memory, this function will return a `std::nullopt`.
 *
 * Page data can _only_ be accessed via page guards. Users of this `BufferPoolManager` are expected to acquire either a
 * `ReadPageGuard` or a `WritePageGuard` depending on the mode in which they would like to access the data, which
 * ensures that any access of data is thread-safe.
 *
 * There can be any number of `ReadPageGuard`s reading the same page of data at a time across different threads.
 * However, all data access must be immutable. If a user wants to mutate the page's data, they must acquire a
 * `WritePageGuard` with `CheckedWritePage` instead.
 *
 * ### Implementation
 *
 * See the implementation details of `CheckedWritePage`.
 *
 * TODO(P1): Add implementation.
 *
 * @param page_id The ID of the page we want to read.
 * @param access_type The type of page access.
 * @return std::optional<ReadPageGuard> An optional latch guard where if there are no more free frames (out of memory)
 * returns `std::nullopt`; otherwise, returns a `ReadPageGuard` ensuring shared and read-only access to a page's data.
 */
auto BufferPoolManager::CheckedReadPage(page_id_t page_id, AccessType access_type) -> std::optional<ReadPageGuard> {
  std::shared_ptr<FrameHeader> frame;
  {
    std::scoped_lock<std::mutex> lock(*bpm_latch_);
    auto it = page_table_.find(page_id);
    if (it != page_table_.end()) {
      frame = frames_[it->second];
      frame->pin_count_++;
      replacer_->RecordAccess(it->second, page_id, access_type);
      replacer_->SetEvictable(it->second, false);
    } else {
      if (!free_frames_.empty()) {
        auto fid = free_frames_.front();
        free_frames_.pop_front();
        frame = frames_[fid];
        frame->page_id_ = page_id;
        frame->is_dirty_ = false;
        frame->pin_count_ = 1;
        page_table_[page_id] = fid;
        SyncRead(fid);
        replacer_->RecordAccess(fid, page_id, access_type);
        replacer_->SetEvictable(fid, false);
      } else {
        auto dfid = replacer_->Evict();
        if (!dfid.has_value()) {
          return std::nullopt;
        }
        auto fid = dfid.value();
        auto pid = frames_[fid]->page_id_;
        frame = frames_[fid];
        if (frames_[fid]->is_dirty_) {
          SyncWrite(fid);
        }
        frame->Reset();
        page_table_.erase(pid);
        page_table_[page_id] = fid;
        frame->page_id_ = page_id;
        frame->is_dirty_ = false;
        frame->pin_count_ = 1;
        SyncRead(fid);
        replacer_->RecordAccess(fid, page_id, access_type);
        replacer_->SetEvictable(fid, false);
      }
    }
  }
  frame->RLock();
  return ReadPageGuard(page_id, frame, replacer_, bpm_latch_, disk_scheduler_);
}

/**
 * @brief A wrapper around `CheckedWritePage` that unwraps the inner value if it exists.
 *
 * If `CheckedWritePage` returns a `std::nullopt`, **this function aborts the entire process.**
 *
 * This function should **only** be used for testing and ergonomic's sake. If it is at all possible that the buffer pool
 * manager might run out of memory, then use `CheckedPageWrite` to allow you to handle that case.
 *
 * See the documentation for `CheckedPageWrite` for more information about implementation.
 *
 * @param page_id The ID of the page we want to read.
 * @param access_type The type of page access.
 * @return WritePageGuard A page guard ensuring exclusive and mutable access to a page's data.
 */
auto BufferPoolManager::WritePage(page_id_t page_id, AccessType access_type) -> WritePageGuard {
  auto guard_opt = CheckedWritePage(page_id, access_type);

  if (!guard_opt.has_value()) {
    fmt::println(stderr, "\n`CheckedWritePage` failed to bring in page {}\n", page_id);
    std::abort();
  }

  return std::move(guard_opt).value();
}

/**
 * @brief `CheckedReadPage` 的一个封装函数。如果内部返回值存在，则直接取出并返回。
 *
 * 如果 `CheckedReadPage` 返回 `std::nullopt`，**该函数会直接终止整个程序（abort）。**
 *
 * 该函数 **仅用于测试或为了代码书写方便**。如果存在 buffer pool 可能耗尽内存的情况，
 * 应该使用 `CheckedReadPage`，这样调用者可以自行处理该情况。
 *
 * 关于实现的更多信息，请参考 `CheckedReadPage` 的文档说明。
 *
 * @param page_id 我们想读取的页面 ID。
 * @param access_type 页面访问类型。
 * @return ReadPageGuard 一个页面保护对象，保证对页面数据的共享且只读访问。
 */
auto BufferPoolManager::ReadPage(page_id_t page_id, AccessType access_type) -> ReadPageGuard {
  auto guard_opt = CheckedReadPage(page_id, access_type);

  if (!guard_opt.has_value()) {
    fmt::println(stderr, "\n`CheckedReadPage` failed to bring in page {}\n", page_id);
    std::abort();
  }

  return std::move(guard_opt).value();
}

/**
 * @brief 不安全地将一个页面的数据刷新（flush）到磁盘。
 *
 * 如果该页面被修改过，则该函数会将页面数据写回磁盘。如果给定页面不在内存中，
 * 则函数返回 `false`。
 *
 * 在这个函数中，你不应该对页面加锁。
 * 这意味着你需要仔细考虑在什么时候修改 `is_dirty_` 标志位。
 *
 * ### 实现说明
 *
 * 你最好在完成 `CheckedReadPage` 和 `CheckedWritePage` 之后再实现这个函数，
 * 因为那时会更容易理解应该如何实现。
 *
 * TODO(P1)：补充实现
 *
 * @param page_id 需要刷新的页面 ID。
 * @return 如果在 page table 中找不到该页面，则返回 `false`；否则返回 `true`。
 */
auto BufferPoolManager::FlushPageUnsafe(page_id_t page_id) -> bool {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  auto it = page_table_.find(page_id);
  if (it != page_table_.end()) {
    auto fid = it->second;
    auto frame = frames_[it->second];
    if (!frame->is_dirty_) {
      return true;
    }
    if (frame->page_id_ == page_id && frame->page_id_ != INVALID_PAGE_ID) {
      SyncWrite(fid);
      frame->is_dirty_ = false;
      return true;
    }
  }
  return false;
}

/**
 * @brief 安全地将一个页面的数据刷新（flush）到磁盘。
 *
 * 如果该页面被修改过，则该函数会将页面数据写回磁盘。如果给定页面不在内存中，
 * 则函数返回 `false`。
 *
 * 在这个函数中，你应该对页面加锁，以确保写入磁盘的数据是一个一致的状态。
 *
 * ### 实现说明
 *
 * 你最好在完成 `CheckedReadPage`、`CheckedWritePage` 以及 PageGuard 中的 `Flush`
 * 之后再实现该函数，因为那时会更容易理解应该如何实现。
 *
 * TODO(P1)：补充实现
 *
 * @param page_id 需要刷新的页面 ID。
 * @return 如果在 page table 中找不到该页面，则返回 `false`；否则返回 `true`。
 */
auto BufferPoolManager::FlushPage(page_id_t page_id) -> bool {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  auto it = page_table_.find(page_id);
  if (it != page_table_.end()) {
    auto fid = it->second;
    auto frame = frames_[it->second];
    if (frame->page_id_ != page_id || page_id == INVALID_PAGE_ID) {
      return false;
    }
    if (frame->is_dirty_) {
      SyncWrite(fid);
      frame->is_dirty_ = false;
      return true;
    }
  }
  return false;
}

/**
 * @brief 不安全地将所有在内存中的页面数据刷新（flush）到磁盘。
 *
 * 在这个函数中，你不应该对页面加锁。
 * 这意味着你需要仔细考虑什么时候修改 `is_dirty_` 标志位。
 *
 * ### 实现说明
 *
 * 你最好在完成 `CheckedReadPage`、`CheckedWritePage` 和 `FlushPage`
 * 之后再实现该函数，因为那时会更容易理解应该如何实现。
 *
 * TODO(P1)：补充实现
 */
void BufferPoolManager::FlushAllPagesUnsafe() {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  for (auto const &[pid, fid] : page_table_) {
    FlushPageUnsafe(pid);
  }
}

/**
 * @brief Flushes all page data that is in memory to disk safely.
 *
 * You should take locks on the pages in this function to ensure that a consistent state is flushed to disk.
 *
 * ### Implementation
 *
 * You should probably leave implementing this function until after you have completed `CheckedReadPage`,
 * `CheckedWritePage`, and `FlushPage`, as it will likely be much easier to understand what to do.
 *
 * TODO(P1): Add implementation
 */
void BufferPoolManager::FlushAllPages() {  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  for (auto const &[pid, fid] : page_table_) {
    FlushPageUnsafe(pid);
  }
}

/**
 * @brief 获取某个页面的 pin count。如果该页面不在内存中，则返回 `std::nullopt`。
 *
 * 该函数是线程安全的。调用者可以在多线程环境下调用此函数，
 * 即使多个线程同时访问同一个页面也没有问题。
 *
 * 该函数主要用于测试。如果实现不正确，
 * 很可能会导致测试程序和自动评分系统（autograder）出错。
 *
 * # 实现说明
 *
 * 我们会使用这个函数来测试你的 buffer pool manager 是否正确地管理了 pin count。
 * 由于 `FrameHeader` 中的 `pin_count_` 字段是一个原子类型（atomic），
 * 你不需要对存储该页面的 frame 加锁。你可以直接使用原子的 `load`
 * 操作安全地读取其值。不过你仍然需要获取 buffer pool 的 latch。
 *
 * 如果你对 atomic 类型不熟悉，可以参考 C++ 官方文档：
 * https://en.cppreference.com/w/cpp/atomic/atomic
 *
 * TODO(P1)：补充实现
 *
 * @param page_id 我们想要获取 pin count 的页面 ID。
 * @return std::optional<size_t> 如果页面存在，则返回其 pin count；否则返回 `std::nullopt`。
 */
auto BufferPoolManager::GetPinCount(page_id_t page_id) -> std::optional<size_t> {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  std::scoped_lock<std::mutex> lock(*bpm_latch_);
  auto it = page_table_.find(page_id);
  if (it != page_table_.end()) {
    auto frame = frames_[it->second];
    return frame->pin_count_;
  }
  return {};
}

}  // namespace bustub
