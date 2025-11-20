#!/usr/bin/env python3
"""配置最安全的 PSRAM 設置"""

print("=" * 50)
print("配置最安全的 PSRAM 設置")
print("=" * 50)

with open('sdkconfig', 'r', encoding='utf-8') as f:
    lines = f.readlines()

new_lines = []
for line in lines:
    # 禁用堆棧使用 PSRAM
    if 'CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY=y' in line:
        new_lines.append('# CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY is not set\n')
        print("✅ 禁用堆棧使用 PSRAM")
    # 禁用 BSS 段使用 PSRAM
    elif 'CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY=y' in line:
        new_lines.append('# CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY is not set\n')
        print("✅ 禁用 BSS 段使用 PSRAM")
    # 使用 CAPS_ALLOC 而不是 MALLOC (更安全)
    elif 'CONFIG_SPIRAM_USE_MALLOC=y' in line:
        new_lines.append('# CONFIG_SPIRAM_USE_MALLOC is not set\n')
        print("✅ 禁用自動 malloc 使用 PSRAM")
    elif '# CONFIG_SPIRAM_USE_CAPS_ALLOC is not set' in line:
        new_lines.append('CONFIG_SPIRAM_USE_CAPS_ALLOC=y\n')
        print("✅ 啟用 CAPS_ALLOC 模式 (手動分配)")
    else:
        new_lines.append(line)

with open('sdkconfig', 'w', encoding='utf-8') as f:
    f.writelines(new_lines)

print("\n💡 CAPS_ALLOC 模式說明:")
print("   - PSRAM 不會自動用於 malloc()")
print("   - 必須使用 heap_caps_malloc(size, MALLOC_CAP_SPIRAM) 來分配 PSRAM")
print("   - 這是最安全的模式，不會在啟動時出問題")
print("\n下一步: idf.py build flash monitor")
