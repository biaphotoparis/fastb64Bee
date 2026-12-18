"""fastb64Bee's plugin for the Bee common judge (docs/common-judge.md, "A project's plugin").

The project is a base64 library (RFC 4648, standard alphabet, '=' padding): fb64_encode and fb64_decode.
A candidate is right when its outputs are the base's, byte for byte, on inputs the judge draws, invalid texts
included (same refusal). Progress is speed, measured on four cases that never pay for one another:

    side a, scenario encode_small   packs of small messages (0 to 96 bytes) to encode
    side b, scenario encode_large   raw files of 4 to 8 MB to encode
    side c, scenario decode_small   packs of small texts (0 to 128 characters) to decode
    side d, scenario decode_large   texts of 5 to 11 MB to decode

The plugin runs in the judge's own process, on the host: it reads the container's outputs only through
reading.Outputs and runs nothing the container produced. It trusts only the base (A) and itself (a reference
codec written here, in Python, from the standard library).
"""

import base64
import binascii
import random

from inputs import Input
from reading import JudgeError, Refusal

SMALL_MAX = 96          # longest small message, in bytes
PACK = 900              # small messages per pack (a pack of texts stays under the instruction count's prefix)
TIMED_PACKS = 128       # packs per small side in a timed repetition
EDGE_SIZES = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 56, 57, 58, 59)


# ---------------------------------------------------------------------- the reference codec

def reference_encode(data):
    return base64.b64encode(data)


def reference_decode(text):
    """The bytes a text decodes to, or None if the text is not canonical standard base64 (the base's rule: length a
    multiple of 4, alphabet only, '=' only as the last one or two characters, unused bits zero)."""
    try:
        data = base64.b64decode(text, validate=True)
    except (binascii.Error, ValueError):
        return None
    return data if base64.b64encode(data) == text else None


# ---------------------------------------------------------------------- packs: records « length, bytes »

def pack(records):
    return b"".join(bytes([len(r)]) + r for r in records)


def unpack(data):
    records, i = [], 0
    while i < len(data):
        n = data[i]
        records.append(data[i + 1:i + 1 + n])
        i += 1 + n
    return records


def encoded_stream(messages):
    """What the harness writes for a pack of messages: records « length, text »."""
    return pack([reference_encode(m) for m in messages])


def decoded_stream(texts):
    """What the harness writes for a pack of texts: records « code, length, bytes »."""
    out = bytearray()
    for t in texts:
        d = reference_decode(t)
        out += b"\x01\x00" if d is None else b"\x00" + bytes([len(d)]) + d
    return bytes(out)


# ---------------------------------------------------------------------- drawing data

def message(rng, longest=SMALL_MAX):
    n = rng.randint(0, longest)
    kind = rng.randrange(6)
    if kind == 0:
        return bytes(n)
    if kind == 1:
        return b"\xff" * n
    if kind == 2:
        return bytes(rng.choice(b"abcdefghij klmnopqrstuvwxyz.,") for _ in range(n))
    return rng.randbytes(n)


def messages(rng, count, longest=SMALL_MAX):
    return [message(rng, longest) for _ in range(count)]


def big(rng, size):
    """A raw file: random, or of a few symbols (the cost of base64 does not depend on the content; the judge draws both)."""
    if rng.randrange(3) == 0:
        return bytes(rng.choice(b"\x00\x01\x7f\xff\x40") for _ in range(4096)) * (size // 4096) + rng.randbytes(size % 4096)
    return rng.randbytes(size)


BAD = (b"\n", b" ", b"-", b"_", b"\x00", b"\xff", b"=", b"*", b"A=", b"==")


def invalid_texts(rng, valid, count):
    """Texts the base must refuse (and the reference with it): a valid text, spoilt in one way."""
    out = []
    for k in range(count):
        t = valid[rng.randrange(len(valid))]
        way = k % 9
        if way == 0 and t:
            t = t[:-1]                                                  # length not a multiple of 4
        elif way == 1:
            t = t + rng.choice((b"A", b"AA", b"AAA"))                   # length not a multiple of 4
        elif way == 2 and t:
            i = rng.randrange(len(t))
            t = t[:i] + rng.choice(BAD[:6]) + t[i + 1:]                 # a character outside the alphabet
        elif way == 3 and len(t) >= 4:
            i = rng.randrange(len(t) - 2)
            t = t[:i] + b"=" + t[i + 1:]                                # '=' inside
        elif way == 4:
            t = t + b"A==="                                             # '=' where data goes on
        elif way == 5 and t.endswith(b"=="):
            t = t[:-3] + bytes([t[-3] ^ 1]) + b"=="                     # unused bits not zero, one byte
        elif way == 6 and t.endswith(b"=") and not t.endswith(b"=="):
            t = t[:-2] + bytes([t[-2] ^ 1]) + b"="                      # unused bits not zero, two bytes
        elif way == 7:
            t = t + b"==" if not t.endswith(b"=") else t + b"="         # too many '='
        else:
            t = b"Zh==" if k % 2 else b"Zm9=" if k % 3 else b"Z==="
        if reference_decode(t) is None:
            out.append(t)
        else:
            out.append(b"Zg=")
    return out


class Project:
    NAME = "fastb64Bee"
    PACKAGES = []                       # the common image is enough
    SOURCES = ["src/*.c", "include/*.h"]
    REQUIRED_SOURCES = ["src/encode.c", "src/decode.c", "include/fastb64.h"]
    TOOLING = ["bee/judge"]
    BASE_HEADERS = ["include/fastb64.h"]
    BUILD = "bee/judge/build.sh"
    PREFIXES = ("fb64_",)
    ALLOWED = ()
    SIDES = ("a", "b", "c", "d")
    SCENARIOS = {"encode_small": "a", "encode_large": "b", "decode_small": "c", "decode_large": "d"}
    INSTRUCTIONS = ("encode_small", "encode_large", "decode_small", "decode_large")
    METRICS = [
        ("throughput_encode_small", "higher", "MB/s"),
        ("throughput_encode_large", "higher", "MB/s"),
        ("throughput_decode_small", "higher", "MB/s"),
        ("throughput_decode_large", "higher", "MB/s"),
    ]
    METHOD = {"throughput": "bytes handled by the scenario (raw bytes to encode, characters to decode) over the "
                            "process's processor time (user + system, read by wait4)"}

    def __init__(self, options):
        if options:
            raise JudgeError("unknown options: " + ", ".join(sorted(options)))

    # -------------------------------------------------------------- inputs

    def corpus(self, tooling):
        """A fixed corpus, drawn here from a fixed seed (the verification and the measurements perturb nothing of it:
        they draw fresh data; the corpus is only the unperturbed backstop): small packs, then large files."""
        rng = random.Random(0x0B64)
        files = [pack(messages(rng, PACK)) for _ in range(8)]
        files += [big(rng, size) for size in (4 * 1024 * 1024, 5 * 1024 * 1024 + 1, 6 * 1024 * 1024 + 2, 90000, 90001, 90002)]
        return [(f"k{i:03d}", d) for i, d in enumerate(files)]

    def inputs(self, a_packs, b_files, c_packs, d_texts):
        """Inputs of the four sides from messages (lists of lists), raw files, text packs (lists of lists of texts)
        and texts."""
        result = []
        for i, m in enumerate(a_packs):
            data = pack(m)
            result.append(Input("a", f"a{i:03d}", data, len(data), encoded_stream(m)))
        for i, d in enumerate(b_files):
            result.append(Input("b", f"b{i:03d}", d, len(d), reference_encode(d)))
        for i, t in enumerate(c_packs):
            data = pack(t)
            result.append(Input("c", f"c{i:03d}", data, len(data), decoded_stream(t)))
        for i, t in enumerate(d_texts):
            result.append(Input("d", f"d{i:03d}", t, len(t), reference_decode(t)))
        return result

    def verification(self, rng, corpus):
        small = [unpack(d) for _, d in corpus[:8]]
        large = [d for _, d in corpus[8:]]
        exhaustive = [bytes(rng.randrange(256) for _ in range(n)) for n in range(SMALL_MAX + 1) for _ in range(3)]
        every_byte = [bytes(range(256))[i:i + n] for n in (1, 2, 3, 4, 5, 30, 96) for i in (0, 100, 160)]
        a_packs = small + [exhaustive, every_byte] + [messages(rng, 200) for _ in range(6)]
        b_files = large + [rng.randbytes(n) for n in EDGE_SIZES] + [rng.randbytes(rng.randint(1, 20000)) for _ in range(6)]
        # texts: valid ones from the same messages, then spoilt ones (the base's refusals, exactly)
        shorter = [m for pk in small[:2] for m in pk if len(m) <= 93]
        valid = [reference_encode(m) for m in shorter]
        c_packs = [[reference_encode(m) for m in pk] for pk in a_packs]
        c_packs += [invalid_texts(rng, valid, 300) for _ in range(4)]
        c_packs += [[bytes(rng.choice(b"AZaz09+/=\n- ") for _ in range(rng.randint(0, 128))) for _ in range(300)]]
        d_valid = [reference_encode(d) for d in large]
        d_texts = d_valid + [reference_encode(rng.randbytes(n)) for n in EDGE_SIZES]
        d_texts += invalid_texts(rng, [t for t in d_valid[3:]] + valid, 12)
        d_texts += [t[:-1] for t in d_valid[:3]] + [t[:len(t) // 2] + b"\n" + t[len(t) // 2 + 1:] for t in d_valid[:2]]
        d_texts += [t + b"A" for t in d_valid[:1]] + [t[:5000] + b"=" + t[5001:] for t in d_valid[:2]]
        return self.inputs(a_packs, b_files, c_packs, d_texts)

    def timed(self, rng, packs, large):
        a_packs = [messages(rng, PACK) for _ in range(packs)]
        c_packs = [[reference_encode(m) for m in messages(rng, PACK)] for _ in range(packs)]
        b_files = [big(rng, rng.randint(4_000_000, 8_000_000)) for _ in range(large)]
        d_texts = [reference_encode(big(rng, rng.randint(4_000_000, 8_000_000))) for _ in range(large)]
        return self.inputs(a_packs, b_files, c_packs, d_texts)

    def repetition(self, rng, corpus):
        return self.timed(rng, TIMED_PACKS, 2)

    def instructions(self, rng, corpus, prefix):
        a_packs = [messages(rng, 300) for _ in range(3)]
        c_packs = [[reference_encode(m) for m in messages(rng, 300)] for _ in range(3)]
        b_files = [big(rng, prefix)]
        d_texts = [reference_encode(big(rng, prefix // 4 * 3))]
        return self.inputs(a_packs, b_files, c_packs, d_texts)

    # -------------------------------------------------------------- verification

    def correct(self, a, b, e, root=""):
        """An input's rule of correctness, the same whatever the mode it passes in. Returns the bytes handled."""
        if e.side in "ac":
            path = f"{root}e/{e.name}" if e.side == "a" else f"{root}d/{e.name}"
        else:
            path = f"{root}e/{e.name}" if e.side == "b" else f"{root}d/{e.name}"
        out_a, out_b = a.require(e.side, path), b.require(e.side, path)
        if e.side == "d":
            code_a, produced_a = a.status("d", f"{root}s/{e.name}")
            code_b, produced_b = b.status("d", f"{root}s/{e.name}")
            if code_a != code_b:
                raise Refusal(f"decoding of {e.name}: code {code_b}, the base gives {code_a}")
            if (produced_a, produced_b) != (len(out_a), len(out_b)):
                raise JudgeError("the harness's status disagrees with its own output: judge badly set up")
            if (code_a == 0) != (e.expected is not None):
                raise JudgeError(f"the base's verdict on {e.name} is not the reference's: judge badly set up")
        if out_b != out_a:
            raise Refusal(f"the output for {e.name} differs from the base's")
        if e.expected is not None and out_a != e.expected:
            raise JudgeError(f"the base does not give the reference output for {e.name}: judge badly set up")
        return len(e.data)

    def verify(self, a, b, inputs):
        for e in inputs:
            self.correct(a, b, e)
        return len(inputs)

    def fixed(self, outputs, corpus):
        return {}

    def scenario(self, s, a, b, inputs, measurement):
        """Each output of the scenario is checked by the rule of correctness, whatever its input."""
        cpu = measurement["user_s"] + measurement["system_s"]
        handled = [self.correct(a, b, e, f"{s}/") for e in inputs if e.side == self.SCENARIOS[s]]
        return {f"throughput_{s}": sum(handled) / 1e6 / cpu if cpu > 0 else None}, len(handled)
