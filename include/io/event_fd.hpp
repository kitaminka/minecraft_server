#pragma once

#include "io/epoll.hpp"
#include "io/epoll_handler.hpp"
#include "io/unique_fd.hpp"

#include <functional>

class EventFd : public IEpollHandler {
public:
  EventFd(Epoll& epoll, std::function<void()> callback);
  ~EventFd();

  void notify();
  void on_read() override;

private:
  UniqueFd event_ufd;
  Epoll& epoll;
  std::function<void()> callback;
};
