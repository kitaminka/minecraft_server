#include "io/event_fd.hpp"
#include "io/unique_fd.hpp"

#include <cerrno>
#include <cstdint>
#include <sys/eventfd.h>
#include <system_error>
#include <unistd.h>
#include <utility>

EventFd::EventFd(Epoll& epoll, std::function<void()> callback) : epoll(epoll), callback(std::move(callback)) {
  event_ufd = UniqueFd(eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC));
  if (!event_ufd.is_active()) {
    throw std::system_error(errno, std::generic_category(), "Failed to create eventfd");
  }

  epoll.add(event_ufd.get_fd(), this);
}

EventFd::~EventFd() {
  if (event_ufd.is_active()) {
    epoll.remove(event_ufd.get_fd());
  }
}

void EventFd::notify() {
  uint64_t value = 1;
  ssize_t written = write(event_ufd.get_fd(), &value, sizeof(value));
  (void)written;
}

void EventFd::on_read() {
  uint64_t value;
  ssize_t bytes_read = read(event_ufd.get_fd(), &value, sizeof(value));
  (void)bytes_read;
  if (callback) {
    callback();
  }
}
