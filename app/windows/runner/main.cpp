// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include <flutter/dart_project.h>
#include <flutter/flutter_view_controller.h>
#include <windows.h>
#include <dwmapi.h>

#include <string>
#include <vector>

#include "flutter_window.h"
#include "utils.h"

#pragma comment(lib, "dwmapi.lib")

namespace {

constexpr wchar_t kSingleInstanceMutexName[] =
    L"Local\\PrismBrowser.Studio.v9.SingleInstance";
constexpr wchar_t kWindowTitle[] = L"Prism Browser Studio";
constexpr DWORD kDwmUseImmersiveDarkMode = 20;
constexpr DWORD kDwmUseImmersiveDarkModeLegacy = 19;
constexpr DWORD kDwmCaptionColor = 35;

void ConfigureHighDpiAwareness() {
  using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
  HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
  if (user32 != nullptr) {
    auto set_context = reinterpret_cast<SetProcessDpiAwarenessContextFn>(
        ::GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (set_context != nullptr &&
        set_context(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
      return;
    }
  }
  ::SetProcessDPIAware();
}

void ApplyWin32DarkTitlebar(HWND hwnd) {
  if (hwnd == nullptr) {
    return;
  }
  const BOOL dark_enabled = TRUE;
  HRESULT hr = ::DwmSetWindowAttribute(
      hwnd, kDwmUseImmersiveDarkMode, &dark_enabled, sizeof(dark_enabled));
  if (FAILED(hr)) {
    ::DwmSetWindowAttribute(hwnd, kDwmUseImmersiveDarkModeLegacy,
                            &dark_enabled, sizeof(dark_enabled));
  }
  const COLORREF caption_color = RGB(0x12, 0x14, 0x1A);
  ::DwmSetWindowAttribute(hwnd, kDwmCaptionColor, &caption_color,
                          sizeof(caption_color));
}

void FocusExistingInstance() {
  HWND existing = ::FindWindowW(nullptr, kWindowTitle);
  if (existing != nullptr) {
    if (::IsIconic(existing)) {
      ::ShowWindow(existing, SW_RESTORE);
    }
    ::SetForegroundWindow(existing);
  }
}

}  // namespace

int APIENTRY wWinMain(_In_ HINSTANCE instance,
                      _In_opt_ HINSTANCE prev,
                      _In_ wchar_t* command_line,
                      _In_ int show_command) {
  HANDLE instance_mutex =
      ::CreateMutexW(nullptr, TRUE, kSingleInstanceMutexName);
  if (instance_mutex == nullptr) {
    return EXIT_FAILURE;
  }
  if (::GetLastError() == ERROR_ALREADY_EXISTS) {
    FocusExistingInstance();
    ::CloseHandle(instance_mutex);
    return EXIT_SUCCESS;
  }

  ConfigureHighDpiAwareness();

  if (!::AttachConsole(ATTACH_PARENT_PROCESS) && ::IsDebuggerPresent()) {
    CreateAndAttachConsole();
  }

  ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  flutter::DartProject project(L"data");
  std::vector<std::string> command_line_arguments = GetCommandLineArguments();
  project.set_dart_entrypoint_arguments(std::move(command_line_arguments));

  FlutterWindow window(project);
  Win32Window::Point origin(40, 40);
  Win32Window::Size size(1360, 860);
  if (!window.Create(kWindowTitle, origin, size)) {
    ::CoUninitialize();
    ::ReleaseMutex(instance_mutex);
    ::CloseHandle(instance_mutex);
    return EXIT_FAILURE;
  }

  ApplyWin32DarkTitlebar(window.GetHandle());
  window.SetQuitOnClose(true);

  ::MSG msg;
  while (::GetMessage(&msg, nullptr, 0, 0)) {
    ::TranslateMessage(&msg);
    ::DispatchMessage(&msg);
  }

  ::CoUninitialize();
  ::ReleaseMutex(instance_mutex);
  ::CloseHandle(instance_mutex);
  return EXIT_SUCCESS;
}
