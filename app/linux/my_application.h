// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
//
// GtkApplication subclass declaration for the Prism Browser Studio Linux runner.
// `linux/main.cc` and `linux/my_application.cc` are compiled directly by
// `linux/CMakeLists.txt`; this header defines the GObject type they share.

#ifndef RUNNER_MY_APPLICATION_H_
#define RUNNER_MY_APPLICATION_H_

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define MY_TYPE_APPLICATION my_application_get_type()
G_DECLARE_FINAL_TYPE(MyApplication, my_application, MY, APPLICATION,
                     GtkApplication)

MyApplication* my_application_new();

G_END_DECLS

#endif  // RUNNER_MY_APPLICATION_H_
