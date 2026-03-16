//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// buffer_pool_manager.h
//
// Identification: src/include/buffer/buffer_pool_manager.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <list>
#include <memory>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

#include "buffer/arc_replacer.h"
#include "common/config.h"
#include "recovery/log_manager.h"
#include "storage/disk/disk_scheduler.h"
#include "storage/page/page.h"
#include "storage/page/page_guard.h"

namespace bustub {

class BufferPoolManager;
class ReadPageGuard;
class WritePageGuard;

/**
 * @brief `BufferPoolManager` 的辅助类，用于管理内存帧及相关元数据。
 *
 * 该类表示缓冲池中每个内存帧的 header，`BufferPoolManager` 会将页面数据存储到这些帧中。
 * 注意：实际的内存帧并不直接存储在 `FrameHeader` 内，而是通过指针引用外部分配的帧，`FrameHeader` 仅存储指向它们的指针。
 *
 * ---
 *
 * 可能对你有兴趣的是，为什么 `data_` 字段是动态分配的 `std::vector`，而不是直接指向某块预分配的内存。
 *
 * 在传统的生产级缓冲池管理器中，缓冲池管理的所有内存通常在初始化时通过一次大规模连续分配完成（类似一次 `malloc` 分配几
 * GB 的连续内存）。 然后这块连续内存会被划分为固定大小的 frame（通常是每 4 KB 一帧）。
 *
 * 在 BusTub 中，我们为每个 frame 单独分配内存（使用
 * `std::vector<char>`），这样可以方便地通过地址检测工具（AddressSanitizer）发现缓冲区溢出。 由于 C++
 * 本身不提供内存安全机制，如果所有帧都连续存储，很容易通过错误的类型转换覆盖其他页面的数据。
 *
 * 如果你愿意尝试使用更高效的数据结构来实现缓冲池管理器也是可以的，但这样做可能会牺牲在后续项目（尤其是 Project
 * 2）中检测缓冲区溢出的能力。
 */
class FrameHeader {
  friend class BufferPoolManager;
  friend class ReadPageGuard;
  friend class WritePageGuard;

 public:
  explicit FrameHeader(frame_id_t frame_id);

  explicit FrameHeader(frame_id_t frame_id_, page_id_t page_id);

 private:
  auto GetData() const -> const char *;
  auto GetDataMut() -> char *;
  void Reset();

  /** @brief 该 FrameHeader 对应的内存帧的 ID 或索引。 */
  const frame_id_t frame_id_;
  page_id_t page_id_;
  /** @brief 该内存帧的读写锁（latch）。 */
  std::shared_mutex rwlatch_;

  /** @brief 当前 frame 的 pin 数量，用于保持页面驻留在内存中。 */
  std::atomic<size_t> pin_count_;

  /** @brief 脏页标志（dirty flag）。 */
  bool is_dirty_;

  /**
   * @brief 指向该 frame 所存储页面数据的指针。
   *
   * 如果该 frame 尚未存储任何页面数据，则 frame 中的数据全为 null 字节。
   */
  std::vector<char> data_;

  /**
   * TODO(P1)：你可以在这里添加你认为必要的成员字段或辅助函数。
   *
   * 一个潜在的优化是存储 `FrameHeader` 当前所持有页面的可选 page ID。
   * 这样可能允许你在 buffer pool manager 中跳过查找对应的 (page ID, frame ID) 对的操作，从而提高效率。
   */

  void RLock() { rwlatch_.lock_shared(); }
  void RUnlock() { rwlatch_.unlock_shared(); }
  void WLock() { rwlatch_.lock(); }
  void WUnlock() { rwlatch_.unlock(); }
};

/**
 * @brief `BufferPoolManager` 类的声明。
 *
 * 正如作业说明中所述，缓冲池负责在主内存的缓冲区和持久化存储之间来回移动物理页面的数据。
 * 它同时充当缓存，将频繁使用的页面保存在内存中以加快访问速度，并将不常用或“冷”页面驱逐回存储。
 *
 * 在尝试实现缓冲池管理器之前，请务必完整阅读作业说明。
 * 同时，你需要先完成 `ArcReplacer` 和 `DiskManager` 类的实现。
 */
class BufferPoolManager {
 public:
  BufferPoolManager(size_t num_frames, DiskManager *disk_manager, LogManager *log_manager = nullptr);
  ~BufferPoolManager();

  auto Size() const -> size_t;
  auto NewPage() -> page_id_t;
  auto DeletePage(page_id_t page_id) -> bool;
  auto CheckedWritePage(page_id_t page_id, AccessType access_type = AccessType::Unknown)
      -> std::optional<WritePageGuard>;
  auto CheckedReadPage(page_id_t page_id, AccessType access_type = AccessType::Unknown) -> std::optional<ReadPageGuard>;
  auto WritePage(page_id_t page_id, AccessType access_type = AccessType::Unknown) -> WritePageGuard;
  auto ReadPage(page_id_t page_id, AccessType access_type = AccessType::Unknown) -> ReadPageGuard;
  auto FlushPageUnsafe(page_id_t page_id) -> bool;
  auto FlushPage(page_id_t page_id) -> bool;
  void FlushAllPagesUnsafe();
  void FlushAllPages();
  auto GetPinCount(page_id_t page_id) -> std::optional<size_t>;

 private:
  /** @brief 缓冲池中的内存帧数量（frame count）。 */
  const size_t num_frames_;

  /** @brief 下一个要分配的页面的 page ID。 */
  std::atomic<page_id_t> next_page_id_;

  /**
   * @brief 保护缓冲池内部数据结构的锁（latch）。
   *
   * TODO(P1)：建议将此注释替换为该 latch 实际保护内容的详细说明。
   */
  std::shared_ptr<std::mutex> bpm_latch_;

  /** @brief 该缓冲池所管理的所有内存帧的 FrameHeader 列表。 */
  std::vector<std::shared_ptr<FrameHeader>> frames_;

  /** @brief 页面表（page table），用于记录页面与缓冲池内存帧之间的映射关系。 */
  std::unordered_map<page_id_t, frame_id_t> page_table_;

  /** @brief 空闲帧列表，用于存放当前没有任何页面数据的内存帧。 */
  std::list<frame_id_t> free_frames_;

  /** @brief 替换器（replacer），用于寻找未被固定（unpinned）的页面或驱逐候选页面。 */
  std::shared_ptr<ArcReplacer> replacer_;

  /** @brief 指向磁盘调度器（DiskScheduler）的指针，与页面 guard 共享，用于页面刷新（flush）。 */
  std::shared_ptr<DiskScheduler> disk_scheduler_;

  /**
   * @brief 指向日志管理器（LogManager）的指针。
   *
   * 注意：P1 项目中请忽略该字段。
   */
  LogManager *log_manager_ __attribute__((__unused__));

  /**
   * TODO(P1)：如果你认为有必要，可以在这里添加额外的私有成员和辅助函数。
   *
   * 在不同访问页面的模式之间，可能会出现很多重复代码。
   *
   * 我们建议实现一个辅助函数，用于返回 **空闲且未存储任何数据的 frame ID**。
   * 此外，你也可以实现一个辅助函数，返回一个已经存储了某页面数据的 `FrameHeader` 的共享指针，或者返回其索引。
   */
  void SyncWrite(frame_id_t fid);
  void SyncRead(frame_id_t fid);
};
}  // namespace bustub
