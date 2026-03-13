//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// disk_scheduler.h
//
// Identification: src/include/storage/disk/disk_scheduler.h
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#pragma once

#include <future>  // NOLINT
#include <optional>
#include <thread>  // NOLINT
#include <vector>

#include "common/channel.h"
#include "storage/disk/disk_manager.h"

namespace bustub {

/**
 * @brief 表示一个供 DiskManager 执行的写请求或读请求。
 */
struct DiskRequest {
  /** 用于指示该请求是写请求还是读请求的标志位。 */
  bool is_write_;

  /**
   * 指向内存区域起始位置的指针，该内存用于存放一个页（page），可能处于以下两种情况之一：
   *  1. 在读操作时：从磁盘读取数据并写入到这块内存中。
   *  2. 在写操作时：将这块内存中的数据写出到磁盘。
   */
  char *data_;

  /** ID of the page being read from / written to disk. */
  page_id_t page_id_;

  /** 用于在请求完成时通知请求发起者的回调函数。 */
  std::promise<bool> callback_;
};

/**
 * @brief DiskScheduler 用于调度磁盘的读写操作。
 *
 * 通过调用 DiskScheduler::Schedule() 并传入一个合适的 DiskRequest 对象来调度一个请求。
 * 调度器维护了一个后台工作线程，该线程会使用 DiskManager 处理已经被调度的请求。
 * 这个后台线程在 DiskScheduler 的构造函数中创建，并在其析构函数中被 join（等待结束）。
 */
class DiskScheduler {
 public:
  explicit DiskScheduler(DiskManager *disk_manager);
  ~DiskScheduler();

  void Schedule(std::vector<DiskRequest> &requests);

  void StartWorkerThread();

  using DiskSchedulerPromise = std::promise<bool>;

  /**
   * @brief 创建一个 Promise 对象。如果你想实现自己的 promise 版本，
   * 可以修改这个函数，使我们的测试用例能够使用你实现的 promise。
   *
   * @return std::promise<bool>
   */
  auto CreatePromise() -> DiskSchedulerPromise { return {}; };

  /**
   * @brief 在磁盘上释放一个页面（page）。
   *
   * 注意：在使用该方法之前，你应该先查看 BufferPoolManager 中 `DeletePage` 的相关文档。
   *
   * @param page_id 需要从磁盘释放的页面的 page ID。
   */
  void DeallocatePage(page_id_t page_id) { disk_manager_->DeletePage(page_id); }

 private:
  /** Pointer to the disk manager. */
  DiskManager *disk_manager_ __attribute__((__unused__));
  /** A shared queue to concurrently schedule and process requests. When the DiskScheduler's destructor is called,
   * `std::nullopt` is put into the queue to signal to the background thread to stop execution. */
  Channel<std::optional<DiskRequest>> request_queue_;
  /** The background thread responsible for issuing scheduled requests to the disk manager. */
  std::optional<std::thread> background_thread_;
};
}  // namespace bustub
