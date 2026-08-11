import sys
import struct

BOOT_MAGIC = 0x544F4F42

def main():
    device_path = sys.argv[1]   # 第一個參數：序列埠路徑
    kernel_path = sys.argv[2]   # 第二個參數：kernel binary 檔案路徑

    with open(kernel_path, "rb") as f:
        kernel_data = f.read()  # 把整個 kernel 檔案讀成 bytes

    header = struct.pack('<II', BOOT_MAGIC, len(kernel_data))
    # 組出 8 bytes：前 4 bytes 是 magic，後 4 bytes 是檔案大小

    with open(device_path, "wb", buffering=0) as tty:
        tty.write(header)        # 先送 header
        tty.write(kernel_data)   # 再送 kernel 本體

    print(f"Sent {len(kernel_data)} bytes to {device_path}")

if __name__ == "__main__":
    main()