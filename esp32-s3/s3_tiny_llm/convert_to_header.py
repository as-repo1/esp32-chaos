#!/usr/bin/env python3
import sys

def bin_to_c_header(bin_path, out_header_path, array_name):
    with open(bin_path, "rb") as f:
        data = f.read()
    
    with open(out_header_path, "w") as f:
        f.write("#pragma once\n")
        f.write("#include <Arduino.h>\n\n")
        f.write(f"const size_t {array_name}_len = {len(data)};\n")
        f.write(f"const uint8_t {array_name}[] PROGMEM = {{\n")
        
        # Write bytes in chunks of 16
        for i in range(0, len(data), 16):
            chunk = data[i:i+16]
            hex_str = ", ".join(f"0x{b:02x}" for b in chunk)
            f.write(f"  {hex_str},\n")
            
        f.write("};\n")
    print(f"Generated {out_header_path} ({len(data)} bytes)")

if __name__ == "__main__":
    bin_to_c_header("s3_tiny_llm/data/tok512.bin", "s3_tiny_llm/tok512_data.h", "tok512_bin")
    bin_to_c_header("s3_tiny_llm/data/stories260K.bin", "s3_tiny_llm/stories260k_data.h", "stories260k_bin")
