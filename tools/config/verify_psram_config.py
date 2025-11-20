#!/usr/bin/env python3
"""驗證 PSRAM 配置是否正確"""

print("=" * 60)
print("驗證 PSRAM 配置")
print("=" * 60)

with open('sdkconfig', 'r', encoding='utf-8') as f:
    content = f.read()

errors = []
warnings = []
ok = []

# 必須啟用的設置
if 'CONFIG_SPIRAM=y' in content:
    ok.append("✅ PSRAM 已啟用")
else:
    errors.append("❌ PSRAM 未啟用")

if 'CONFIG_SPIRAM_MODE_OCT=y' in content:
    ok.append("✅ Octal 模式")
else:
    errors.append("❌ 不是 Octal 模式")

if 'CONFIG_SPIRAM_BOOT_INIT=y' in content:
    ok.append("✅ 啟動時初始化")
else:
    warnings.append("⚠️  未啟用啟動初始化")

if 'CONFIG_SPIRAM_USE_CAPS_ALLOC=y' in content:
    ok.append("✅ CAPS_ALLOC 模式")
else:
    warnings.append("⚠️  不是 CAPS_ALLOC 模式")

# 必須禁用的設置（會導致卡住）
if '# CONFIG_SPIRAM_MEMTEST is not set' in content or 'CONFIG_SPIRAM_MEMTEST=n' in content:
    ok.append("✅ 記憶體測試已禁用")
else:
    errors.append("❌ 記憶體測試未禁用（會卡住！）")

if '# CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY is not set' in content:
    ok.append("✅ 堆棧不使用 PSRAM")
else:
    errors.append("❌ 堆棧使用 PSRAM（會卡住！）")

if '# CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY is not set' in content:
    ok.append("✅ BSS 段不使用 PSRAM")
else:
    errors.append("❌ BSS 段使用 PSRAM（會卡住！）")

# 顯示結果
print("\n正確的設置:")
for item in ok:
    print(f"  {item}")

if warnings:
    print("\n警告:")
    for item in warnings:
        print(f"  {item}")

if errors:
    print("\n錯誤:")
    for item in errors:
        print(f"  {item}")
    print("\n❌ 配置有錯誤，可能導致系統卡住！")
    exit(1)
else:
    print("\n✅ 配置正確！可以編譯了。")
    print("\n執行: idf.py build flash monitor")
    exit(0)
