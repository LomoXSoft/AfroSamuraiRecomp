"""Compare the patched GPU packet decoder against its original register path.

Set AFRO_PATCHED_SDK to an installed, patched ReXGlue source tree. Use the
SDK's ring buffer and Type-0 decoder with a small register file in place of
a graphics device. No disc or GPU required.
"""
import os
from pathlib import Path
import subprocess
import tempfile


HARNESS = r"""
#include <rex/memory/ring_buffer.h>
#include <cstdio>
#include <cstring>
using namespace rex;
#define REXGPU_ERROR(...) ((void)0)
#define REXCVAR_GET(name) name

struct CommandProcessor {
  struct Registers { uint32_t values[0xc000]; } data{};
  Registers* register_file_ = &data;
  bool afro_context_writes = false;
  unsigned fallback = 0;
  bool ExecutePacketType0(memory::RingBuffer* reader, uint32_t packet);

  void WriteRegister(uint32_t index, uint32_t value) {
    ++fallback;
    data.values[index] = value;
  }
  void WriteRegisterRangeFromRing(memory::RingBuffer* ring, uint32_t base, uint32_t count) {
    auto range = ring->BeginRead(count * 4);
    auto write = [&](const uint8_t* src, uint32_t length) {
      for (uint32_t i = 0; i < length / 4; ++i)
        WriteRegister(base++, byte_swap(reinterpret_cast<const uint32_t*>(src)[i]));
    };
    write(range.first, range.first_length);
    write(range.second, range.second_length);
    ring->EndRead(range);
  }
};

#include "decoder.inc"

int main() {
  uint32_t storage[2048];
  for (uint32_t i = 0; i < 2048; ++i) storage[i] = 0x1234ABCDu * (i + 1);
  memory::RingBuffer ring(reinterpret_cast<uint8_t*>(storage), sizeof(storage));
  static CommandProcessor ref, test;
  test.afro_context_writes = true;
  int cases = 0;
  // Scratch, coherency, gamma, context boundaries, constants and extended registers.
  for (uint32_t index : {0x578, 0xA31, 0x1922, 0x1fff, 0x2000, 0x2001, 0x2100,
                         0x23fe, 0x23ff, 0x2400, 0x4000, 0x4800, 0x4900, 0x7fff})
  for (uint32_t count : {1, 2, 3, 7, 32, 1024, 1025})
  for (uint32_t start : {0, 1023, 2046, 2047})
  for (bool repeat : {true, false})
  for (bool truncated : {true, false}) {
    uint32_t packet = ((count - 1) << 16) | (repeat << 15) | index;
    ring.set_write_offset((start + count - truncated) * 4);
    auto run = [&](CommandProcessor& cp) {
      std::memset(cp.data.values + index, 0, count * 4);
      cp.fallback = 0;
      ring.set_read_offset(start * 4);
      bool ok = cp.ExecutePacketType0(&ring, packet);
      return ok != truncated && ring.read_offset() == (truncated ? start * 4 : ring.write_offset());
    };
    bool direct = !repeat && index >= 0x2000 && index + count <= 0x2400;
    if (!run(ref) || !run(test) || std::memcmp(&ref.data, &test.data, sizeof(test.data)) ||
        ref.fallback != (truncated ? 0u : count) || test.fallback != (direct ? 0u : ref.fallback)) {
      std::fprintf(stderr, "index=%x count=%u start=%u repeat=%d truncated=%d\n",
                   index, count, start, repeat, truncated);
      return 1;
    }
    ++cases;
  }
  std::printf("%d Type-0 comparisons passed\n", cases);
}
"""


def main():
    if not os.getenv("AFRO_PATCHED_SDK"):
        print("skip: set AFRO_PATCHED_SDK to test GPU context writes")
        return
    sdk = Path(os.environ["AFRO_PATCHED_SDK"]).resolve()
    src = (sdk / "src/graphics/command_processor.cpp").read_text(encoding="utf-8")
    start = src.index("bool CommandProcessor::ExecutePacketType0(")
    end = src.index("\n}", start) + 2
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        (tmp / "decoder.inc").write_text(src[start:end], encoding="utf-8")
        (tmp / "test.cpp").write_text(HARNESS, encoding="utf-8")
        exe = tmp / "test.exe"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++23", "-O2",
                        "-DNDEBUG", "-I", sdk / "include", "test.cpp",
                        sdk / "src/core/ring_buffer.cpp", "-o", exe], cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)


if __name__ == "__main__":
    main()
