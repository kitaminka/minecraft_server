#pragma once

#include "io/epoll.hpp"
#include "io/unique_fd.hpp"

#include <csignal>

class SignalHandler : public IEpollHandler {
public:
  SignalHandler(Epoll& epoll);
  ~SignalHandler();

  static void block_signals();

  void on_read() override;

private:
  UniqueFd ufd;
  Epoll& epoll;

  static sigset_t create_sigmask();
};
