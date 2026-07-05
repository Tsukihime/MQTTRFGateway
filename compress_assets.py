import os
import gzip
import shutil
from SCons.Script import COMMAND_LINE_TARGETS

Import("env")

# Пути
PROJECT_DIR = env.get("PROJECT_DIR")
HTML_FILE = os.path.join(PROJECT_DIR, "webpage", "index.html")
GZ_FILE = os.path.join(PROJECT_DIR, "webpage", "index.html.gz")
HEADER_FILE = os.path.join(PROJECT_DIR, "src", "webpage_embed.h")

def compress_and_generate_header():
    if not os.path.exists(HTML_FILE):
        print(f"\n[GZIP SCRIPT] ERROR: {HTML_FILE} not found!")
        return

    print(f"\n[GZIP SCRIPT] Compressing {HTML_FILE} -> {GZ_FILE}...")
    
    # Сжимаем
    with open(HTML_FILE, 'rb') as f_in:
        with gzip.open(GZ_FILE, 'wb', compresslevel=9) as f_out:
            shutil.copyfileobj(f_in, f_out)
    
    print("[GZIP SCRIPT] Compression finished successfully!")

    # Генерируем .h файл для include
    print(f"[HEADER] Generating {HEADER_FILE}...")
    
    with open(GZ_FILE, 'rb') as f:
        data = f.read()

    with open(HEADER_FILE, 'w', encoding='utf-8') as f:
        f.write("#pragma once\n")
        f.write("#include <Arduino.h>\n\n")
        f.write("// Auto-generated from webpage/index.html\n")
        f.write("// Size: {} bytes (gzipped)\n\n".format(len(data)))
        
        f.write("const uint8_t INDEX_HTML_GZ[] PROGMEM = {\n")
        
        for i, byte in enumerate(data):
            f.write("0x{:02X},".format(byte))
            if (i + 1) % 16 == 0:
                f.write("\n")
        
        f.write("\n};\n\n")
        f.write("const size_t INDEX_HTML_GZ_LEN = {};\n".format(len(data)))

    print("[HEADER] Header generated successfully!\n")


if "clean" not in COMMAND_LINE_TARGETS:
    compress_and_generate_header()