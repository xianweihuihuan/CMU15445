//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// page_guard.h
//
// Identification: src/include/storage/page/page_guard.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <memory>

#include "buffer/arc_replacer.h"
#include "buffer/buffer_pool_manager.h"
#include "storage/disk/disk_scheduler.h"
#include "storage/page/page.h"

namespace bustub {

class BufferPoolManager;
class FrameHeader;

/**
 * @brief 一个 RAII 对象，用于提供对某个数据页的线程安全的只读访问。
 *
 * BusTub 系统与缓冲池中页面数据交互的 **唯一方式** 应该是通过 page guard。
 * 由于 `ReadPageGuard` 是一个 RAII 对象，系统不需要手动对页面的 latch 进行加锁和解锁。
 *
 * 通过 `ReadPageGuard`，可以有多个线程同时共享对同一页面数据的读取权限。
 * 但是，只要某个页面上存在任何 `ReadPageGuard`，就意味着没有线程可以修改该页面的数据。
 */
class ReadPageGuard {
  /**
   * @brief 只有 BufferPoolManager 才允许创建一个有效的 `ReadPageGuard` 对象。
   */
  friend class BufferPoolManager;

 public:
  /**
   * @brief `ReadPageGuard` 的默认构造函数。
   *
   * 注意：我们**绝对不希望**使用一个仅通过默认构造创建的 guard。之所以仍然定义这个默认构造函数，
   * 只是为了允许在栈上放置一个“未初始化”的 guard，然后稍后通过 `=` 的 **移动赋值（move assignment）**
   * 来对其进行初始化。
   *
   * **使用未初始化的 page guard 属于未定义行为（undefined behavior）。**
   *
   * 换句话说，获取一个有效的 `ReadPageGuard` 的唯一方式是通过 buffer pool manager。
   */
  ReadPageGuard() = default;

  ReadPageGuard(const ReadPageGuard &) = delete;
  auto operator=(const ReadPageGuard &) -> ReadPageGuard & = delete;
  ReadPageGuard(ReadPageGuard &&that) noexcept;
  auto operator=(ReadPageGuard &&that) noexcept -> ReadPageGuard &;
  auto GetPageId() const -> page_id_t;
  auto GetData() const -> const char *;
  template <class T>
  auto As() const -> const T * {
    return reinterpret_cast<const T *>(GetData());
  }
  auto IsDirty() const -> bool;
  void Flush();
  void Drop();
  ~ReadPageGuard();

 private:
  /** @brief 只有缓冲池管理器（BufferPoolManager）才被允许构造一个有效的 `ReadPageGuard`。 */
  explicit ReadPageGuard(page_id_t page_id, std::shared_ptr<FrameHeader> frame, std::shared_ptr<ArcReplacer> replacer,
                         std::shared_ptr<std::mutex> bpm_latch, std::shared_ptr<DiskScheduler> disk_scheduler);

  /** @brief 我们正在保护（guard）的页面的页面 ID。 */
  page_id_t page_id_;

  /**
   * @brief 持有当前 guard 所保护页面的 frame。
   *
   * 这个 page guard 的几乎所有操作都应该通过这个指向 `FrameHeader` 的 shared_ptr 来完成。
   */
  std::shared_ptr<FrameHeader> frame_;

  /**
   * @brief 一个指向缓冲池替换器（replacer）的 shared_ptr。
   *
   * 由于缓冲池本身无法知道这个 `ReadPageGuard` 什么时候被析构，
   * 因此我们在这里保存一个指向 buffer pool 的 replacer 的指针，
   * 以便在 guard 析构时将对应的 frame 标记为可驱逐（evictable）。
   */
  std::shared_ptr<ArcReplacer> replacer_;

  /**
   * @brief 一个指向缓冲池锁（latch）的 shared_ptr。
   *
   * 由于缓冲池无法知道这个 `ReadPageGuard` 何时被析构，
   * 因此我们在这里保存一个指向缓冲池 latch 的指针，
   * 以便在需要更新 buffer pool 中 replacer 的 frame 驱逐状态时能够获取该锁。
   */
  std::shared_ptr<std::mutex> bpm_latch_;

  /**
   * @brief 一个指向缓冲池磁盘调度器（disk scheduler）的 shared_ptr。
   *
   * 在需要将页面刷新（flush）到磁盘时使用。
   */
  std::shared_ptr<DiskScheduler> disk_scheduler_;

  /**
   * @brief 该 `ReadPageGuard` 的有效性标志。
   *
   * 由于我们必须允许构造“无效”的 page guard（参见上面的说明），
   * 因此需要维护一个状态来表示当前的 page guard 是否有效。
   * 注意，默认构造函数会自动将该字段设置为 `false`。
   *
   * 如果不维护这个标志，那么在移动构造函数或移动赋值运算符中，
   * 可能会对无效成员执行析构或调用 `Drop()`，从而导致段错误（segmentation fault）。
   */
  bool is_valid_{false};

  /**
   * TODO(P1)：你可以在这里添加你认为必要的任何成员字段。
   *
   * 如果你想追求额外的（本不存在的）风格分，并且想更“高大上”，
   * 可以考虑使用 `std::shared_lock` 类型来实现 latch（锁）机制，
   * 而不是手动调用 `lock` 和 `unlock`。
   */
};

/**
 * @brief 一个 RAII 对象，用于为页面数据提供线程安全的写访问。
 *
 * BusTub 系统与缓冲池页面数据交互的唯一方式就是通过 page guard。
 * 由于 `WritePageGuard` 是一个 RAII 对象，系统无需手动对页面的 latch
 * 进行加锁和解锁。
 *
 * 当持有 `WritePageGuard` 时，同一时间只能有一个线程对该页面的数据
 * 拥有独占访问权。这意味着 `WritePageGuard` 的持有者可以任意修改该
 * 页面中的数据。
 *
 * 但是，只要某个页面存在一个 `WritePageGuard`，就意味着同一时间
 * 不可能再存在针对该页面的其他 `WritePageGuard`，也不能存在任何
 * `ReadPageGuard`。
 */
class WritePageGuard {
  /** @brief 只有缓冲池管理器（BufferPoolManager）被允许构造一个有效的 `WritePageGuard`。 */
  friend class BufferPoolManager;

 public:
  /**
   * @brief `WritePageGuard` 的默认构造函数。
   *
   * 注意：我们**绝对不希望**使用一个仅通过默认构造得到的 guard。
   * 定义这个默认构造函数的唯一原因，是为了能够在栈上创建一个
   * “未初始化（uninitialized）” 的 guard，然后之后通过 `=` 进行
   * **移动赋值（move assignment）** 来初始化它。
   *
   * **使用未初始化的 page guard 的行为是未定义的（undefined behavior）。**
   *
   * 换句话说，获取一个有效的 `WritePageGuard` 的唯一方式是
   * 通过 BufferPoolManager。
   */
  WritePageGuard() = default;

  WritePageGuard(const WritePageGuard &) = delete;
  auto operator=(const WritePageGuard &) -> WritePageGuard & = delete;
  WritePageGuard(WritePageGuard &&that) noexcept;
  auto operator=(WritePageGuard &&that) noexcept -> WritePageGuard &;
  auto GetPageId() const -> page_id_t;
  auto GetData() const -> const char *;
  template <class T>
  auto As() const -> const T * {
    return reinterpret_cast<const T *>(GetData());
  }
  auto GetDataMut() -> char *;
  template <class T>
  auto AsMut() -> T * {
    return reinterpret_cast<T *>(GetDataMut());
  }
  auto IsDirty() const -> bool;
  void Flush();
  void Drop();
  ~WritePageGuard();

 private:
  /** @brief 只有缓冲池管理器（BufferPoolManager）被允许构造一个有效的 `WritePageGuard`。 */
  explicit WritePageGuard(page_id_t page_id, std::shared_ptr<FrameHeader> frame, std::shared_ptr<ArcReplacer> replacer,
                          std::shared_ptr<std::mutex> bpm_latch, std::shared_ptr<DiskScheduler> disk_scheduler);

  /** @brief 我们正在保护（guard）的页面的 page ID。 */
  page_id_t page_id_;

  /**
   * @brief 保存当前 guard 所保护页面所在的 frame。
   *
   * 几乎所有对该 page guard 的操作，都应该通过这个指向 `FrameHeader`
   * 的 shared_ptr 来完成。
   */
  std::shared_ptr<FrameHeader> frame_;

  /**
   * @brief 指向缓冲池替换器（replacer）的 shared_ptr。
   *
   * 由于缓冲池管理器无法知道这个 `WritePageGuard` 何时被析构，
   * 因此需要在 guard 内部保存一个指向 replacer 的指针。
   * 这样在 guard 析构时，可以将对应的 frame 设置为可驱逐（evictable）。
   */
  std::shared_ptr<ArcReplacer> replacer_;

  /**
   * @brief 指向缓冲池（BufferPoolManager）锁（latch）的 shared_ptr。
   *
   * 由于缓冲池管理器无法知道这个 `WritePageGuard` 何时会被析构，
   * 因此 guard 内部需要保存一个指向 buffer pool latch 的指针。
   *
   * 当 guard 析构并需要更新 frame 在 replacer 中的可驱逐状态（evictable）
   * 时，需要获取这个 latch 来保证对 buffer pool 内部数据结构的修改是线程安全的。
   */
  std::shared_ptr<std::mutex> bpm_latch_;

  /**
   * @brief 指向缓冲池磁盘调度器（DiskScheduler）的 shared_ptr。
   *
   * 当需要将页面刷新（flush）到磁盘时，会使用这个调度器。
   */
  std::shared_ptr<DiskScheduler> disk_scheduler_;

  /**
   * @brief 该 `WritePageGuard` 的有效性标志（validity flag）。
   *
   * 由于我们必须允许构造无效（invalid）的 page guard（见上面的文档说明），
   * 因此需要维护某种状态来指示这个 page guard 当前是否是有效的。
   * 注意：默认构造函数会自动将该字段设置为 `false`。
   *
   * 如果没有维护这个标志，那么在 move 构造函数或 move 赋值运算符中，
   * 可能会尝试析构或调用 `Drop()` 来释放一个无效对象的成员，
   * 从而导致段错误（segmentation fault）。
   */
  bool is_valid_{false};

  /**
   * TODO(P1)：如果你认为有必要，可以在这里添加额外的成员变量。
   *
   * 如果想要额外的（不存在的）风格加分，并且想更优雅，
   * 可以考虑使用 `std::unique_lock` 来管理 latch，而不是手动调用
   * `lock()` 和 `unlock()`。
   */
};

}  // namespace bustub
