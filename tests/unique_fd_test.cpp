#include "io/unique_fd.hpp"

#include <cerrno>
#include <fcntl.h>
#include <gtest/gtest.h>
#include <unistd.h>

namespace {
bool is_fd_open(int fd) { return fcntl(fd, F_GETFD) != -1 || errno != EBADF; }

int make_pipe_read_fd() {
  int fds[2]{-1, -1};
  EXPECT_EQ(pipe(fds), 0);
  close(fds[1]);
  return fds[0];
}
}

TEST(UniqueFdTest, DefaultIsInactive) {
  UniqueFd fd;
  EXPECT_EQ(fd.get_fd(), -1);
  EXPECT_FALSE(fd.is_active());

  fd.reset();
  EXPECT_EQ(fd.get_fd(), -1);
  EXPECT_FALSE(fd.is_active());
}

TEST(UniqueFdTest, ResetClosesOwnedFd) {
  int raw_fd = make_pipe_read_fd();
  ASSERT_TRUE(is_fd_open(raw_fd));

  UniqueFd ufd(raw_fd);
  EXPECT_EQ(ufd.get_fd(), raw_fd);
  EXPECT_TRUE(ufd.is_active());

  ufd.reset();
  EXPECT_EQ(ufd.get_fd(), -1);
  EXPECT_FALSE(ufd.is_active());
  EXPECT_FALSE(is_fd_open(raw_fd));

  ufd.reset();
  EXPECT_FALSE(ufd.is_active());
}

TEST(UniqueFdTest, DestructorClosesOwnedFd) {
  int raw_fd = make_pipe_read_fd();
  ASSERT_TRUE(is_fd_open(raw_fd));

  {
    UniqueFd ufd(raw_fd);
    EXPECT_TRUE(ufd.is_active());
  }

  EXPECT_FALSE(is_fd_open(raw_fd));
}

TEST(UniqueFdTest, MoveConstructorTransfersOwnership) {
  int raw_fd = make_pipe_read_fd();
  UniqueFd source(raw_fd);

  UniqueFd dest(std::move(source));
  EXPECT_FALSE(source.is_active());
  EXPECT_EQ(source.get_fd(), -1);
  EXPECT_TRUE(dest.is_active());
  EXPECT_EQ(dest.get_fd(), raw_fd);
  EXPECT_TRUE(is_fd_open(raw_fd));
}

TEST(UniqueFdTest, MoveAssignmentClosesPreviousAndTransfersOwnership) {
  int old_raw_fd = make_pipe_read_fd();
  int new_raw_fd = make_pipe_read_fd();

  UniqueFd dest(old_raw_fd);
  UniqueFd source(new_raw_fd);

  dest = std::move(source);
  EXPECT_FALSE(is_fd_open(old_raw_fd));
  EXPECT_TRUE(is_fd_open(new_raw_fd));
  EXPECT_FALSE(source.is_active());
  EXPECT_EQ(source.get_fd(), -1);
  EXPECT_TRUE(dest.is_active());
  EXPECT_EQ(dest.get_fd(), new_raw_fd);
}
