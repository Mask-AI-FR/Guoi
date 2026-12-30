// pidfd_open(): a handle that says when a program has ended, and that never
// means another program that got the same number later.
//
// The header of glibc 2.39 (Ubuntu 24.04) forgets to say that these are C
// functions, and then the linker looks for C++ ones that do not exist.
#pragma once

#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>

extern "C" {
#include <sys/pidfd.h>
}
