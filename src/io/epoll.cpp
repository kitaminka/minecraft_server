#include <cerrno>
#include <cstring>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <system_error>
#include <unistd.h>

#include "io/epoll.hpp"
#include "logger/logger.hpp"

Epoll::Epoll() : epoll_ufd(UniqueFd(epoll_create1(EPOLL_CLOEXEC))) {
  if (!epoll_ufd.is_active()) {
    throw std::system_error(errno, std::generic_category(), "Epoll: Creating socket failed");
  }
}

void Epoll::add(int fd, IEpollHandler* handler) { modify(fd, handler, EPOLL_CTL_ADD, EPOLLIN); }

void Epoll::enable_writing_flag(int fd, IEpollHandler* handler) { modify(fd, handler, EPOLL_CTL_MOD, EPOLLIN | EPOLLOUT); }

void Epoll::disable_writing_flag(int fd, IEpollHandler* handler) { modify(fd, handler, EPOLL_CTL_MOD, EPOLLIN); }

void Epoll::remove(int fd) noexcept {
  int err = ctl(fd, nullptr, EPOLL_CTL_DEL, 0);
  if (err == 0) {
    logger::debug("Epoll: Deleting socket {} succeeded", fd);
  } else if (err != ENOENT && err != EBADF) {
    logger::error("Epoll: Deleting socket {} failed: {}", fd, std::strerror(err));
  }
}

void Epoll::modify(int fd, IEpollHandler* handler, int op, uint32_t events) {
  if (int err = ctl(fd, handler, op, events); err != 0) {
    throw std::system_error(err, std::generic_category(), std::format("Epoll: {} socket failed", op));
  }
  logger::debug("Epoll: op {} on socket {} succeeded", op, fd);
}

int Epoll::ctl(int fd, IEpollHandler* handler, int op, uint32_t events) noexcept {
  epoll_event socket_event{};
  epoll_event* event_ptr = nullptr;
  if (handler) {
    socket_event.events = events;
    socket_event.data.ptr = handler;
    event_ptr = &socket_event;
  }

  if (epoll_ctl(epoll_ufd.get_fd(), op, fd, event_ptr) < 0) {
    return errno;
  }
  return 0;
}

int Epoll::wait() {
  int event_count = epoll_wait(epoll_ufd.get_fd(), events, MAX_EVENTS, TIMEOUT);
  return event_count;
}

void Epoll::stop_loop() { loop_running = false; }

void Epoll::start_loop() {
  loop_running = true;

  while (loop_running) {
    int event_count = wait();

    logger::debug("Epoll: Received {} event(s)", event_count);

    if (event_count < 0 && errno != EINTR) {
      loop_running = false;
    } else {
      for (int i = 0; i < event_count; i++) {
        epoll_event event = events[i];

        auto handler = static_cast<IEpollHandler*>(event.data.ptr);

        if (event.events & EPOLLIN) {
          handler->on_read();
        }
        if (event.events & EPOLLOUT) {
          handler->on_write();
        }
      }
    }

    if (post_process_callback) {
      post_process_callback();
    }
  }
}

void Epoll::set_post_process_callback(std::function<void()> callback) { post_process_callback = callback; }
