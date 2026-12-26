"""Blobs are a 4-byte length and the bytes."""
import hashlib, struct, sys
data, at = open(sys.argv[1], "rb").read(), 0
answers = [f"python hashlib sha256, {sys.version.split()[0]}".encode()]
while at < len(data):
    size = struct.unpack_from("<I", data, at)[0]
    answers.append(hashlib.sha256(data[at + 4 : at + 4 + size]).hexdigest().encode())
    at += 4 + size
open(sys.argv[2], "wb").write(b"".join(struct.pack("<I", len(a)) + a for a in answers))
