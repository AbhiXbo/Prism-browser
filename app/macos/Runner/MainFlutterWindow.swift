// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

import Cocoa
import FlutterMacOS

class MainFlutterWindow: NSWindow {
  override func awakeFromNib() {
    let flutterViewController = FlutterViewController()
    let initialFrame = self.frame
    self.contentViewController = flutterViewController
    self.setFrame(initialFrame, display: true)

    self.title = "Prism Browser Studio"
    self.appearance = NSAppearance(named: .darkAqua)
    self.backgroundColor = NSColor(
      srgbRed: 0x12 / 255.0,
      green: 0x14 / 255.0,
      blue: 0x1A / 255.0,
      alpha: 1.0
    )
    self.titlebarAppearsTransparent = true
    self.styleMask.insert(.fullSizeContentView)
    self.minSize = NSSize(width: 960, height: 640)

    RegisterGeneratedPlugins(registry: flutterViewController)

    super.awakeFromNib()
  }
}
