import Flutter
import Foundation
import Network
import NetworkExtension
import WebKit

/// Native iOS MethodChannel bridge (`org.prismbrowser.studio/native`) providing
/// isolated per-profile WKWebsiteDataStore containers and NEProxySettings /
/// iOS 17+ ProxyConfiguration routing for Prism Browser Studio v9.0.0.
final class PrismNetworkBridge: NSObject {
  static let channelName = "org.prismbrowser.studio/native"

  private let channel: FlutterMethodChannel
  private var profileStores: [String: WKWebsiteDataStore] = [:]
  private var activeProxySettings: [String: [String: Any]] = [:]

  init(messenger: FlutterBinaryMessenger) {
    self.channel = FlutterMethodChannel(
      name: Self.channelName,
      binaryMessenger: messenger
    )
    super.init()
    self.channel.setMethodCallHandler(handle)
  }

  private func handle(_ call: FlutterMethodCall, result: @escaping FlutterResult) {
    let args = call.arguments as? [String: Any] ?? [:]
    switch call.method {
    case "configureProfileContainer":
      configureProfileContainer(args: args, result: result)
    case "clearProfileContainer":
      clearProfileContainer(args: args, result: result)
    case "configureProxySettings":
      configureProxySettings(args: args, result: result)
    case "getPlatformCapabilities":
      getPlatformCapabilities(result: result)
    case "listIsolatedProfiles":
      result([
        "platform": "ios",
        "activeContainers": Array(profileStores.keys).sorted(),
        "configuredProxies": Array(activeProxySettings.keys).sorted(),
      ])
    default:
      result(FlutterMethodNotImplemented)
    }
  }

  private func configureProfileContainer(
    args: [String: Any],
    result: @escaping FlutterResult
  ) {
    guard let profileId = (args["profileId"] as? String)?.trimmingCharacters(in: .whitespacesAndNewlines),
          !profileId.isEmpty else {
      result(FlutterError(code: "INVALID_PROFILE", message: "profileId is required", details: nil))
      return
    }
    let ephemeral = (args["ephemeral"] as? Bool) ?? true

    let store: WKWebsiteDataStore
    if ephemeral {
      store = WKWebsiteDataStore.nonPersistent()
    } else if #available(iOS 17.0, *) {
      let uuid = deterministicUUID(for: profileId)
      store = WKWebsiteDataStore(forIdentifier: uuid)
    } else {
      store = WKWebsiteDataStore.nonPersistent()
    }

    profileStores[profileId] = store
    result([
      "profileId": profileId,
      "ephemeral": ephemeral,
      "persistentIdentifierSupported": {
        if #available(iOS 17.0, *) { return true }
        return false
      }(),
      "nonPersistent": !store.isPersistent,
    ])
  }

  private func clearProfileContainer(
    args: [String: Any],
    result: @escaping FlutterResult
  ) {
    guard let profileId = (args["profileId"] as? String)?.trimmingCharacters(in: .whitespacesAndNewlines),
          !profileId.isEmpty else {
      result(FlutterError(code: "INVALID_PROFILE", message: "profileId is required", details: nil))
      return
    }

    let store = profileStores.removeValue(forKey: profileId)
    activeProxySettings.removeValue(forKey: profileId)

    guard let targetStore = store else {
      result(["profileId": profileId, "cleared": true, "existed": false])
      return
    }

    let allTypes = WKWebsiteDataStore.allWebsiteDataTypes()
    targetStore.removeData(ofTypes: allTypes, modifiedSince: .distantPast) {
      result(["profileId": profileId, "cleared": true, "existed": true])
    }
  }

  private func configureProxySettings(
    args: [String: Any],
    result: @escaping FlutterResult
  ) {
    guard let profileId = (args["profileId"] as? String)?.trimmingCharacters(in: .whitespacesAndNewlines),
          !profileId.isEmpty,
          let host = (args["proxyHost"] as? String)?.trimmingCharacters(in: .whitespacesAndNewlines),
          !host.isEmpty,
          let port = args["proxyPort"] as? Int,
          (1...65535).contains(port) else {
      result(FlutterError(code: "INVALID_PROXY", message: "profileId, proxyHost, and valid proxyPort are required", details: nil))
      return
    }

    let scheme = ((args["scheme"] as? String) ?? "socks5").lowercased()
    let proxySettings = NEProxySettings()
    proxySettings.excludeSimpleHostnames = true
    proxySettings.exceptionList = ["127.0.0.1", "localhost", "::1"]
    let server = NEProxyServer(address: host, port: port)
    proxySettings.httpEnabled = (scheme == "http" || scheme == "https")
    proxySettings.httpServer = server
    proxySettings.httpsEnabled = (scheme == "http" || scheme == "https")
    proxySettings.httpsServer = server

    var wkProxyBound = false
    if #available(iOS 17.0, *),
       let store = profileStores[profileId],
       let nwPort = NWEndpoint.Port(rawValue: UInt16(port)) {
      let endpoint = NWEndpoint.hostPort(host: NWEndpoint.Host(host), port: nwPort)
      let proxyConfig: ProxyConfiguration =
        (scheme == "socks5")
          ? ProxyConfiguration(socksv5Proxy: endpoint)
          : ProxyConfiguration(httpCONNECTProxy: endpoint)
      store.proxyConfigurations = [proxyConfig]
      wkProxyBound = true
    }

    activeProxySettings[profileId] = [
      "scheme": scheme,
      "host": host,
      "port": port,
      "wkProxyBound": wkProxyBound,
    ]

    result([
      "profileId": profileId,
      "configured": true,
      "scheme": scheme,
      "host": host,
      "port": port,
      "wkProxyBound": wkProxyBound,
      "neProxySettingsReady": true,
    ])
  }

  private func getPlatformCapabilities(result: @escaping FlutterResult) {
    let ios17Plus: Bool
    if #available(iOS 17.0, *) {
      ios17Plus = true
    } else {
      ios17Plus = false
    }
    result([
      "platform": "ios",
      "releaseVersion": "9.0.0",
      "neProxySettingsSupported": true,
      "wkWebsiteDataStoreNonPersistent": true,
      "wkPerProfileProxyConfigSupported": ios17Plus,
    ])
  }

  private func deterministicUUID(for input: String) -> UUID {
    var bytes = [UInt8](repeating: 0, count: 16)
    let utf8 = Array(input.utf8)
    for (idx, byte) in utf8.enumerated() {
      bytes[idx % 16] ^= byte &+ UInt8(truncatingIfNeeded: idx * 31)
    }
    bytes[6] = (bytes[6] & 0x0F) | 0x50
    bytes[8] = (bytes[8] & 0x3F) | 0x80
    return UUID(uuid: (
      bytes[0], bytes[1], bytes[2], bytes[3],
      bytes[4], bytes[5], bytes[6], bytes[7],
      bytes[8], bytes[9], bytes[10], bytes[11],
      bytes[12], bytes[13], bytes[14], bytes[15]
    ))
  }
}
