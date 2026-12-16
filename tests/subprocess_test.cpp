#include "subprocess/subprocess.hpp"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace subprocess {
namespace {

TEST(OptionTest, BitwiseOperatorsCombineFlags) {
  // Arrange
  Option flags = Option::kNone;

  // Act
  flags |= Option::kSearchUserPath;
  flags |= Option::kEnableAsync;

  // Assert
  EXPECT_EQ(flags & Option::kSearchUserPath, Option::kSearchUserPath);
  EXPECT_EQ(flags & Option::kEnableAsync, Option::kEnableAsync);
  EXPECT_EQ(flags & Option::kCombinedStdoutStderr, Option::kNone);
}

TEST(ProcessTest, DefaultConstructedHandleIsInvalidAndZeroSizeOverhead) {
  // Arrange
  Process proc;
  std::array<char, 16> buf{};

  // Act & Assert
  EXPECT_EQ(sizeof(Process), sizeof(struct subprocess_s));
  EXPECT_FALSE(static_cast<bool>(proc));
  EXPECT_EQ(proc.native_handle(), nullptr);

  EXPECT_THROW(static_cast<void>(proc.IsAlive()), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.Join()), std::logic_error);
  EXPECT_THROW(proc.Terminate(), std::logic_error);
  EXPECT_THROW(proc.Detach(), std::logic_error);
  EXPECT_THROW(proc.WriteStdin("data"), std::logic_error);
  EXPECT_THROW(proc.CloseStdin(), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadStdout(buf)), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadStderr(buf)), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadAllStdout()), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadAllStderr()), std::logic_error);
}

TEST(ProcessTest, ConstructAndJoinCapturesStdoutAndExitCode) {
  // Arrange
  Process proc({"/bin/sh", "-c", "printf 'hello world'"});

  // Act
  const int exit_code = proc.Join();
  const int cached_exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_TRUE(static_cast<bool>(proc));
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(cached_exit_code, 0);
  EXPECT_EQ(output, "hello world");
}

TEST(ProcessTest, PropagatesNonZeroExitCode) {
  // Arrange
  Process proc({"/bin/sh", "-c", "exit 42"});

  // Act
  const int exit_code = proc.Join();

  // Assert
  EXPECT_EQ(exit_code, 42);
}

TEST(ProcessTest, CapturesSeparateStdoutAndStderr) {
  // Arrange
  Process proc(
      {"/bin/sh", "-c", "printf 'out-stream'; printf 'err-stream' >&2"});

  // Act
  const int exit_code = proc.Join();
  const std::string stdout_data = proc.ReadAllStdout();
  const std::string stderr_data = proc.ReadAllStderr();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(stdout_data, "out-stream");
  EXPECT_EQ(stderr_data, "err-stream");
}

TEST(ProcessTest, CombinedStdoutStderrMergesStreamsAndRejectsStderrReads) {
  // Arrange
  Process proc({"/bin/sh", "-c", "printf 'out:'; printf 'err' >&2"},
               {.flags = Option::kCombinedStdoutStderr});
  std::array<char, 16> buf{};

  // Act
  const int exit_code = proc.Join();
  const std::string combined = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(combined, "out:err");
  EXPECT_THROW(static_cast<void>(proc.ReadStderr(buf)), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadAllStderr()), std::logic_error);
}

TEST(ProcessTest, WritesAndClosesStdinForChildProcess) {
  // Arrange
  Process proc({"cat"},
               {.flags = Option::kSearchUserPath | Option::kEnableAsync});

  // Act
  proc.WriteStdin("hello\nworld");
  proc.CloseStdin();
  proc.CloseStdin();  // Idempotent when already closed.
  const std::string echoed = proc.ReadAllStdout();
  const int exit_code = proc.Join();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(echoed, "hello\nworld");
  EXPECT_THROW(proc.WriteStdin("late"), std::logic_error);
}

TEST(ProcessTest, SearchUserPathFindsExecutableByName) {
  // Arrange
  Process proc({"echo", "via-path"}, {.flags = Option::kSearchUserPath});

  // Act
  const int exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(output, "via-path\n");
}

TEST(ProcessTest, EmptyEnvironmentByDefaultWhenNotInherited) {
  // Arrange
  Process proc({"env"}, {.flags = Option::kSearchUserPath});

  // Act
  const int exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_TRUE(output.empty());
}

TEST(ProcessTest, CustomEnvironmentIsPassedToChild) {
  // Arrange
  Process proc({"env"},
               {.flags = Option::kSearchUserPath,
                .environment = std::vector<std::string>{"FOO=bar", "EMPTY="}});

  // Act
  const int exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_NE(output.find("FOO=bar\n"), std::string::npos);
  EXPECT_NE(output.find("EMPTY=\n"), std::string::npos);
}

TEST(ProcessTest, InheritEnvironmentPreservesParentVariables) {
  // Arrange
  Process proc({"env"}, {.flags = Option::kSearchUserPath |
                                  Option::kInheritEnvironment});

  // Act
  const int exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_FALSE(output.empty());
}

TEST(ProcessTest, WorkingDirectoryChangesChildCwd) {
  // Arrange
  const std::string target_dir = "/";
  Process proc({"pwd"}, {.flags = Option::kSearchUserPath,
                         .working_directory = target_dir});

  // Act
  const int exit_code = proc.Join();
  const std::string output = proc.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(output, target_dir + "\n");
}

TEST(ProcessTest, AsyncNoWaitReadsIncrementallyAndRejectsReadAll) {
  // Arrange
  Process proc({"/bin/sh", "-c", "sleep 0.1; printf 'async-ok'"},
               {.flags = Option::kEnableAsync | Option::kEnableAsyncNoWait});

  // Act
  EXPECT_THROW(static_cast<void>(proc.ReadAllStdout()), std::logic_error);
  EXPECT_THROW(static_cast<void>(proc.ReadAllStderr()), std::logic_error);

  std::string collected;
  std::array<char, 64> buffer{};
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline) {
    const std::size_t n = proc.ReadStdout(buffer);
    if (n > 0) {
      collected.append(buffer.data(), n);
    } else if (!proc.IsAlive()) {
      const std::size_t tail = proc.ReadStdout(buffer);
      if (tail > 0) {
        collected.append(buffer.data(), tail);
        continue;
      }
      break;
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  }
  const int exit_code = proc.Join();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(collected, "async-ok");
}

TEST(ProcessTest, TerminateStopsRunningChildAndIsSafeAfterJoin) {
  // Arrange
  Process proc({"sleep", "30"}, {.flags = Option::kSearchUserPath});

  // Act
  const bool alive_before = proc.IsAlive();
  proc.Terminate();
  const int exit_code = proc.Join();
  const bool alive_after = proc.IsAlive();
  // Must be a safe no-op after Join (must never signal process group 0).
  proc.Terminate();

  // Assert
  EXPECT_TRUE(alive_before);
  EXPECT_NE(exit_code, 0);
  EXPECT_FALSE(alive_after);
}

TEST(ProcessTest, DestructorTerminatesAndReapsRunningChildWithoutBlocking) {
  // Arrange
  const auto start = std::chrono::steady_clock::now();

  // Act
  {
    Process proc({"sleep", "30"}, {.flags = Option::kSearchUserPath});
    EXPECT_TRUE(proc.IsAlive());
  }
  const auto elapsed = std::chrono::steady_clock::now() - start;

  // Assert
  EXPECT_LT(elapsed, std::chrono::seconds(5));
}

TEST(ProcessTest, MoveConstructorAndMoveAssignmentTransferOwnership) {
  // Arrange
  Process first({"/bin/sh", "-c", "printf 'moved-ok'"});
  Process sleeping({"sleep", "30"}, {.flags = Option::kSearchUserPath});

  // Act
  Process moved_ctor(std::move(first));
  EXPECT_FALSE(static_cast<bool>(first));
  EXPECT_TRUE(static_cast<bool>(moved_ctor));

  sleeping = std::move(moved_ctor);
  EXPECT_FALSE(static_cast<bool>(moved_ctor));
  EXPECT_TRUE(static_cast<bool>(sleeping));

  const int exit_code = sleeping.Join();
  const std::string output = sleeping.ReadAllStdout();

  // Assert
  EXPECT_EQ(exit_code, 0);
  EXPECT_EQ(output, "moved-ok");
}

TEST(ProcessTest, DetachReleasesOwnershipWithoutBlocking) {
  // Arrange
  Process proc({"sleep", "0.05"}, {.flags = Option::kSearchUserPath});

  // Act
  proc.Detach();

  // Assert
  EXPECT_FALSE(static_cast<bool>(proc));
  EXPECT_EQ(proc.native_handle(), nullptr);
  EXPECT_THROW(static_cast<void>(proc.Join()), std::logic_error);
}

TEST(ProcessTest, ConstructorThrowsInvalidArgumentOnMalformedInputs) {
  // Arrange
  std::string embedded_nul = "echo";
  embedded_nul.push_back('\0');
  embedded_nul.append("tail");

  // Act & Assert
  EXPECT_THROW(Process(std::vector<std::string>{}), std::invalid_argument);
  EXPECT_THROW(Process({""}), std::invalid_argument);
  EXPECT_THROW(Process({"/bin/echo", embedded_nul}), std::invalid_argument);
  EXPECT_THROW(
      Process({"/bin/true"},
              {.environment = std::vector<std::string>{"MISSING_EQUALS"}}),
      std::invalid_argument);
  EXPECT_THROW(Process({"/bin/true"},
                       {.environment = std::vector<std::string>{"=VALUE"}}),
               std::invalid_argument);
  EXPECT_THROW(
      Process({"/bin/true"},
              {.environment = std::vector<std::string>{"K=" + embedded_nul}}),
      std::invalid_argument);
  EXPECT_THROW(Process({"/bin/true"}, {.working_directory = ""}),
               std::invalid_argument);
}

TEST(ProcessTest, ConstructorThrowsTypedErrors) {
  // Arrange & Act & Assert: non-existent executable.
  try {
    Process({"/nonexistent_binary_for_subprocess_test"});
    FAIL() << "Expected subprocess::Error for nonexistent executable.";
  } catch (const Error& err) {
    EXPECT_EQ(err.code(), subprocess_error_not_found);
    EXPECT_TRUE(static_cast<bool>(err.os_error()));
    EXPECT_FALSE(std::string_view(err.what()).empty());
  }

  // Invalid options: kEnableAsyncNoWait without kEnableAsync.
  try {
    Process({"/bin/true"}, {.flags = Option::kEnableAsyncNoWait});
    FAIL() << "Expected subprocess::Error for invalid async options.";
  } catch (const Error& err) {
    EXPECT_EQ(err.code(), subprocess_error_invalid_options);
  }

  // Invalid environment: kInheritEnvironment with explicit custom environment.
  try {
    Process({"/bin/true"}, {.flags = Option::kInheritEnvironment,
                            .environment = std::vector<std::string>{"A=1"}});
    FAIL() << "Expected subprocess::Error for conflicting environment options.";
  } catch (const Error& err) {
    EXPECT_EQ(err.code(), subprocess_error_invalid_environment);
  }
}

}  // namespace
}  // namespace subprocess
