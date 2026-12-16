#include "io/signal_handler.hpp"
#include "io/epoll.hpp"
#include "io/unique_fd.hpp"
#include "logger/logger.hpp"

#include <csignal>
#include <string.h>
#include <sys/signalfd.h>
#include <unistd.h>

SignalHandler::SignalHandler(Epoll& epoll) : epoll(epoll) {
  sigset_t sigmask = create_sigmask();
  pthread_sigmask(SIG_BLOCK, &sigmask, nullptr);

  ufd = UniqueFd(signalfd(-1, &sigmask, SFD_NONBLOCK | SFD_CLOEXEC));
  logger::debug("SignalHandler: Created file descriptor: {}", ufd.get_fd());
  epoll.add(ufd.get_fd(), this);
}

void SignalHandler::block_signals() {
  sigset_t sigmask = create_sigmask();
  pthread_sigmask(SIG_BLOCK, &sigmask, nullptr);
}

sigset_t SignalHandler::create_sigmask() {
  sigset_t sigmask;
  sigemptyset(&sigmask);
  sigaddset(&sigmask, SIGINT);
  sigaddset(&sigmask, SIGTERM);
  return sigmask;
}

SignalHandler::~SignalHandler() { epoll.remove(ufd.get_fd()); }

void SignalHandler::on_read() {
  signalfd_siginfo info{};
  read(ufd.get_fd(), &info, sizeof(info));
  logger::debug("Got signal: {}", strsignal(info.ssi_signo));

  if (info.ssi_signo == SIGINT || info.ssi_signo == SIGTERM) {
    logger::info("Stopping server...");
    epoll.stop_loop();
  }
}
