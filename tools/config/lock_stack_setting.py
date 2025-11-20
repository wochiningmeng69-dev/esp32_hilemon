#!/usr/bin/env python3
"""
永久禁用 SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY
這個設置會導致 PSRAM 崩潰
"""

import sys

print("=" * 60)
print("鎖定 PSRAM 堆棧設置")
print("=" * 60)

try:
    with open('sdkconfig', 'r', encoding='utf-8') as f:
        content = f.read()
    
    # 替換設置
    original = content
    content = content.replace(
        'CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY=y',
        '# CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY is not set'
    )
    
    if content != original:
        with open('sdkconfig', 'w', encoding='utf-8') as f:
            f.write(content)
        print("✅ 已禁用 SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY")
        print("\n⚠️  重要：這個設置會導致 PSRAM 崩潰！")
        print("   每次編譯前都要運行此腳本確保設置正確")
        sys.exit(0)
    else:
        print("✅ 設置已經正確")
        sys.exit(0)
        
except Exception as e:
    print(f"❌ 錯誤: {e}")
    sys.exit(1)
