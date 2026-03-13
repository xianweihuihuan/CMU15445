//===----------------------------------------------------------------------===//
//
//                         BusTub
//
// disk_scheduler.cpp
//
// Identification: src/storage/disk/disk_scheduler.cpp
//
// Copyright (c) 2015-2025, Carnegie Mellon University Database Group
//
//===----------------------------------------------------------------------===//

#include "storage/disk/disk_scheduler.h"
#include <vector>
#include "common/macros.h"
#include "storage/disk/disk_manager.h"

namespace bustub {

DiskScheduler::DiskScheduler(DiskManager *disk_manager) : disk_manager_(disk_manager) {
  // UNIMPLEMENTED("TODO(P1): Add implementation.");
  //  Spawn the background thread
  background_thread_.emplace([&] { StartWorkerThread(); });
}

DiskScheduler::~DiskScheduler() {
  // Put a `std::nullopt` in the queue to signal to exit the loop
  request_queue_.Put(std::nullopt);
  if (background_thread_.has_value()) {
    background_thread_->join();
  }
}

/**
 * TODO(P1)：补充实现
 *
 * @brief 调度一个请求，使 DiskManager 执行该请求。
 *
 * @param requests 需要被调度的请求。
 */
void DiskScheduler::Schedule(std::vector<DiskRequest> &requests) {
  for (auto &i : requests) {
    request_queue_.Put(std::move(i));
  }
}

/**
 * TODO(P1)：补充实现
 *
 * @brief 后台工作线程的函数，用于处理已经调度的请求。
 *
 * 只要 DiskScheduler 存在，后台线程就需要持续处理请求。也就是说，
 * 该函数在 ~DiskScheduler() 被调用之前不应返回。析构时需要确保该函数能够正常退出。
 */
void DiskScheduler::StartWorkerThread() {
  std::optional<DiskRequest> dreq;
  while ((dreq = request_queue_.Get()) != std::nullopt) {
    if (dreq->is_write_) {
      disk_manager_->WritePage(dreq->page_id_, dreq->data_);
    } else {
      disk_manager_->ReadPage(dreq->page_id_, dreq->data_);
    }
    dreq->callback_.set_value(true);
  }
}

}  // namespace bustub
