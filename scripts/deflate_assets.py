"""Build-time encoder. Firmware needs only its existing zlib decoder."""
import zlib

def pack(data):
    data = bytes(data)
    original = zlib.compress(data, 9)
    try:
        import zopfli.zlib  # pip install zopfli==0.4.3
    except ModuleNotFoundError:
        # Keep the original fetch/regeneration path usable without extra tools.
        print("Zopfli unavailable, using zlib level 9")
        return original
    best = min(original, zopfli.zlib.compress(data, numiterations=25), key=len)
    assert zlib.decompress(best) == data
    print(f"DEFLATE {len(data)}: {len(original)} -> {len(best)}")
    return best
