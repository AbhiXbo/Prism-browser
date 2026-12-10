// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.8 — Localization Table
// Zero third-party Dart dependencies (Flutter SDK only).

import 'package:flutter/material.dart';

/// 6-language localization table for Prism Browser Studio v0.1.0-alpha.8:
/// English (en), Hindi (hi), German (de), Japanese (ja), Spanish (es), Chinese (zh).
class PrismL10n {
  const PrismL10n(this.localeCode);

  final String localeCode;

  static const List<String> supportedCodes = <String>[
    'en',
    'hi',
    'de',
    'ja',
    'es',
    'zh',
  ];

  static const Map<String, String> languageNames = <String, String>{
    'en': 'English',
    'hi': 'हिन्दी',
    'de': 'Deutsch',
    'ja': '日本語',
    'es': 'Español',
    'zh': '中文',
  };

  static const Map<String, Map<String, String>> _strings = <String, Map<String, String>>{
    'en': <String, String>{
      'app_title': 'Prism Browser Studio',
      'nav_profiles': 'Profiles',
      'nav_proxies': 'Proxies & Migration',
      'nav_automation': 'Automation & AI',
      'nav_backups': 'Backups & Sync',
      'nav_security': 'Security Vault',
      'nav_diagnostics': 'Diagnostics',
      'cmd_palette_hint': 'Search profiles, commands, or jump to screen (Ctrl+K)',
      'btn_new_profile': 'New Profile',
      'btn_launch': 'Launch',
      'btn_stop': 'Stop',
      'btn_auto_repair': '1-Click Auto-Repair',
      'status_running': 'Running',
      'status_stopped': 'Stopped',
      'ramfs_ephemeral': 'RAMFS Ephemeral',
      'coherence_score': 'Coherence Score',
      'stealth_audit': '25-Vector Stealth Audit',
      'mcp_console': 'AI Agent & MCP Console',
    },
    'hi': <String, String>{
      'app_title': 'प्रिज्म ब्राउज़र स्टूडियो',
      'nav_profiles': 'प्रोफ़ाइल',
      'nav_proxies': 'प्रॉक्सी व माइग्रेशन',
      'nav_automation': 'ऑटोमेशन व AI',
      'nav_backups': 'बैकअप व सिंक',
      'nav_security': 'सुरक्षा वॉल्ट',
      'nav_diagnostics': 'डायग्नोस्टिक्स',
      'cmd_palette_hint': 'प्रोफ़ाइल या कमांड खोजें (Ctrl+K)',
      'btn_new_profile': 'नई प्रोफ़ाइल',
      'btn_launch': 'लॉन्च करें',
      'btn_stop': 'रोकें',
      'btn_auto_repair': '1-क्लिक ऑटो-रिपेयर',
      'status_running': 'चालू है',
      'status_stopped': 'बंद है',
      'ramfs_ephemeral': 'RAMFS अस्थायी',
      'coherence_score': 'कोहेरेंस स्कोर',
      'stealth_audit': '25-वेक्टर स्टेल्थ ऑडिट',
      'mcp_console': 'AI एजेंट व MCP कंसोल',
    },
    'de': <String, String>{
      'app_title': 'Prism Browser Studio',
      'nav_profiles': 'Profile',
      'nav_proxies': 'Proxys & Migration',
      'nav_automation': 'Automatisierung & KI',
      'nav_backups': 'Backups & Sync',
      'nav_security': 'Sicherheits-Tresor',
      'nav_diagnostics': 'Diagnose',
      'cmd_palette_hint': 'Profile oder Befehle suchen (Strg+K)',
      'btn_new_profile': 'Neues Profil',
      'btn_launch': 'Starten',
      'btn_stop': 'Stoppen',
      'btn_auto_repair': '1-Klick-Reparatur',
      'status_running': 'Aktiv',
      'status_stopped': 'Gestoppt',
      'ramfs_ephemeral': 'RAMFS Flüchtig',
      'coherence_score': 'Kohärenz-Wert',
      'stealth_audit': '25-Vektor-Stealth-Audit',
      'mcp_console': 'KI-Agent & MCP-Konsole',
    },
    'ja': <String, String>{
      'app_title': 'Prism Browser Studio',
      'nav_profiles': 'プロファイル',
      'nav_proxies': 'プロキシ・移行',
      'nav_automation': '自動化・AI',
      'nav_backups': 'バックアップ・同期',
      'nav_security': 'セキュリティ保管庫',
      'nav_diagnostics': '診断',
      'cmd_palette_hint': 'プロファイルやコマンドを検索 (Ctrl+K)',
      'btn_new_profile': '新規プロファイル',
      'btn_launch': '起動',
      'btn_stop': '停止',
      'btn_auto_repair': 'ワンクリック修復',
      'status_running': '実行中',
      'status_stopped': '停止中',
      'ramfs_ephemeral': 'RAMFS 一時実行',
      'coherence_score': '整合性スコア',
      'stealth_audit': '25ベクター ステルス監査',
      'mcp_console': 'AIエージェント・MCPコンソール',
    },
    'es': <String, String>{
      'app_title': 'Prism Browser Studio',
      'nav_profiles': 'Perfiles',
      'nav_proxies': 'Proxies y Migración',
      'nav_automation': 'Automatización e IA',
      'nav_backups': 'Copias y Sincro',
      'nav_security': 'Bóveda de Seguridad',
      'nav_diagnostics': 'Diagnóstico',
      'cmd_palette_hint': 'Buscar perfiles o comandos (Ctrl+K)',
      'btn_new_profile': 'Nuevo Perfil',
      'btn_launch': 'Iniciar',
      'btn_stop': 'Detener',
      'btn_auto_repair': 'Autoreparar 1-Clic',
      'status_running': 'En ejecución',
      'status_stopped': 'Detenido',
      'ramfs_ephemeral': 'RAMFS Efímero',
      'coherence_score': 'Puntuación de Coherencia',
      'stealth_audit': 'Auditoría Stealth 25-Vectores',
      'mcp_console': 'Consola Agente IA y MCP',
    },
    'zh': <String, String>{
      'app_title': 'Prism 浏览器工作室',
      'nav_profiles': '配置文件',
      'nav_proxies': '代理与迁移',
      'nav_automation': '自动化与 AI',
      'nav_backups': '备份与同步',
      'nav_security': '安全保险库',
      'nav_diagnostics': '诊断中心',
      'cmd_palette_hint': '搜索配置文件或命令 (Ctrl+K)',
      'btn_new_profile': '新建配置',
      'btn_launch': '启动',
      'btn_stop': '停止',
      'btn_auto_repair': '一键自动修复',
      'status_running': '运行中',
      'status_stopped': '已停止',
      'ramfs_ephemeral': 'RAMFS 内存运行',
      'coherence_score': '一致性评分',
      'stealth_audit': '25维隐身审计',
      'mcp_console': 'AI 代理与 MCP 控制台',
    },
  };

  String t(String key) {
    final table = _strings[localeCode] ?? _strings['en']!;
    return table[key] ?? _strings['en']![key] ?? key;
  }

  static PrismL10n of(BuildContext context, {String fallback = 'en'}) {
    final code = Localizations.maybeLocaleOf(context)?.languageCode ?? fallback;
    return PrismL10n(supportedCodes.contains(code) ? code : 'en');
  }
}
