"""Source-independent trace extraction and inversion for IntMod.

This module intentionally uses only the Python standard library and data read
from the player ELF.  It does not import generated descriptors or author-side
challenge code.
"""

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import struct
import subprocess
from typing import Any, Iterable


MASK32 = (1 << 32) - 1
MASK64 = (1 << 64) - 1
FIELD_PRIME = 65521
DESCRIPTOR_SIZE = 64
DESCRIPTOR_BLOCK_COUNT = 8
MAX_DESCRIPTOR_COUNT = 256

PT_LOAD = 1
ELFCLASS64 = 2
ELFDATA2LSB = 1
EM_X86_64 = 62

OPCODE_NAMES = (
    "ADD_ROL",
    "XOR_ROL",
    "MUL_ODD",
    "ROTATE",
    "SWAP",
    "FIELD_STEP",
    "COMPARE_SHARE",
    "FINISH",
)

ELF_HEADER = struct.Struct("<16sHHIQQQIHHHHHH")
PROGRAM_HEADER = struct.Struct("<IIQQQQQQ")
DESCRIPTOR_IMAGE = struct.Struct("<I4xQQI4I4xQI4x")


class IntModSolveError(RuntimeError):
    """Raised when an ELF, trace, or recovered solution fails validation."""


@dataclass(frozen=True)
class Segment:
    offset: int
    virtual_address: int
    file_size: int
    memory_size: int
    flags: int


@dataclass(frozen=True)
class DescriptorImage:
    metadata_address: int
    descriptors_address: int
    count: int
    entry_pc: int
    initial_key: tuple[int, int, int, int]
    initial_cookie: int
    entry_trap: int


@dataclass(frozen=True)
class ControlState:
    logical_pc: int
    key: tuple[int, int, int, int]
    cookie: int
    expected_trap: int


@dataclass(frozen=True)
class Operation:
    logical_pc: int
    opcode: int
    destination: int
    source: int
    auxiliary: int
    rotation: int
    immediate: int
    backend: int
    trap: int
    encoded_successor: int
    key_contribution: int
    next_pc: int
    next_trap: int
    terminal: bool

    @property
    def opcode_name(self) -> str:
        if 0 <= self.opcode < len(OPCODE_NAMES):
            return OPCODE_NAMES[self.opcode]
        return f"UNKNOWN_{self.opcode}"

    def to_dict(self) -> dict[str, Any]:
        return {
            "logical_pc": self.logical_pc,
            "opcode": self.opcode,
            "opcode_name": self.opcode_name,
            "destination": self.destination,
            "source": self.source,
            "auxiliary": self.auxiliary,
            "rotation": self.rotation,
            "immediate": self.immediate,
            "backend": self.backend,
            "trap": self.trap,
            "encoded_successor": self.encoded_successor,
            "key_contribution": self.key_contribution,
            "next_pc": self.next_pc,
            "next_trap": self.next_trap,
            "terminal": self.terminal,
        }

    @classmethod
    def from_dict(cls, value: dict[str, Any]) -> Operation:
        fields = (
            "logical_pc",
            "opcode",
            "destination",
            "source",
            "auxiliary",
            "rotation",
            "immediate",
            "backend",
            "trap",
            "encoded_successor",
            "key_contribution",
            "next_pc",
            "next_trap",
        )
        try:
            numbers = {field: int(value[field]) for field in fields}
            terminal = bool(value["terminal"])
        except (KeyError, TypeError, ValueError) as error:
            raise IntModSolveError("trace contains a malformed operation") from error
        return cls(**numbers, terminal=terminal)


@dataclass(frozen=True)
class Trace:
    descriptor_count: int
    entry_pc: int
    operations: tuple[Operation, ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "format": "intmod-logical-trace-v1",
            "descriptor_count": self.descriptor_count,
            "entry_pc": self.entry_pc,
            "reachable_count": len(self.operations),
            "operations": [operation.to_dict() for operation in self.operations],
        }

    @classmethod
    def from_dict(cls, value: dict[str, Any]) -> Trace:
        if value.get("format") != "intmod-logical-trace-v1":
            raise IntModSolveError("unsupported trace format")
        try:
            descriptor_count = int(value["descriptor_count"])
            entry_pc = int(value["entry_pc"])
            raw_operations = value["operations"]
        except (KeyError, TypeError, ValueError) as error:
            raise IntModSolveError("trace header is malformed") from error
        if not isinstance(raw_operations, list):
            raise IntModSolveError("trace operations must be an array")
        operations = tuple(Operation.from_dict(item) for item in raw_operations)
        trace = cls(descriptor_count, entry_pc, operations)
        _validate_trace(trace)
        return trace


class ElfImage:
    """Minimal ELF64 reader based on PT_LOAD mappings, not section names."""

    def __init__(self, path: Path | str):
        self.path = Path(path)
        try:
            self.bytes = self.path.read_bytes()
        except OSError as error:
            raise IntModSolveError(f"cannot read ELF: {self.path}") from error
        if len(self.bytes) < ELF_HEADER.size:
            raise IntModSolveError("input is too small to be an ELF64 binary")

        header = ELF_HEADER.unpack_from(self.bytes)
        identity = header[0]
        if identity[:4] != b"\x7fELF":
            raise IntModSolveError("input is not an ELF binary")
        if identity[4] != ELFCLASS64 or identity[5] != ELFDATA2LSB:
            raise IntModSolveError("solver requires a little-endian ELF64 binary")
        machine = header[2]
        program_offset = header[5]
        program_entry_size = header[9]
        program_count = header[10]
        if machine != EM_X86_64:
            raise IntModSolveError("solver requires an x86-64 player binary")
        if program_entry_size != PROGRAM_HEADER.size:
            raise IntModSolveError("unexpected ELF64 program-header size")
        table_end = program_offset + (program_entry_size * program_count)
        if table_end > len(self.bytes):
            raise IntModSolveError("truncated ELF program-header table")

        segments: list[Segment] = []
        for index in range(program_count):
            entry_offset = program_offset + (index * program_entry_size)
            values = PROGRAM_HEADER.unpack_from(self.bytes, entry_offset)
            segment_type, flags, offset, address, _, file_size, memory_size, _ = values
            if segment_type != PT_LOAD:
                continue
            if offset + file_size > len(self.bytes):
                raise IntModSolveError("truncated ELF load segment")
            segments.append(Segment(offset, address, file_size, memory_size, flags))
        if not segments:
            raise IntModSolveError("ELF has no loadable segments")
        self.segments = tuple(segments)

    def read_virtual(self, address: int, size: int) -> bytes:
        if address < 0 or size < 0:
            raise IntModSolveError("negative ELF virtual-memory range")
        end = address + size
        for segment in self.segments:
            segment_end = segment.virtual_address + segment.file_size
            if segment.virtual_address <= address and end <= segment_end:
                file_offset = segment.offset + (address - segment.virtual_address)
                return self.bytes[file_offset : file_offset + size]
        raise IntModSolveError(
            f"ELF virtual range 0x{address:x}..0x{end:x} is not file-backed"
        )

    def descriptor_image_candidates(self) -> Iterable[DescriptorImage]:
        for segment in self.segments:
            if segment.file_size < DESCRIPTOR_IMAGE.size:
                continue
            first = (-segment.virtual_address) & 7
            limit = segment.file_size - DESCRIPTOR_IMAGE.size
            for relative_offset in range(first, limit + 1, 8):
                file_offset = segment.offset + relative_offset
                if struct.unpack_from("<I", self.bytes, file_offset)[0] != 1:
                    continue
                values = DESCRIPTOR_IMAGE.unpack_from(self.bytes, file_offset)
                (
                    version,
                    descriptors_address,
                    count,
                    entry_pc,
                    key0,
                    key1,
                    key2,
                    key3,
                    cookie,
                    entry_trap,
                ) = values
                if version != 1:
                    continue
                if not (1 <= count <= MAX_DESCRIPTOR_COUNT):
                    continue
                if entry_pc >= count or entry_trap >= 3:
                    continue
                try:
                    self.read_virtual(descriptors_address, count * DESCRIPTOR_SIZE)
                except IntModSolveError:
                    continue
                yield DescriptorImage(
                    segment.virtual_address + relative_offset,
                    descriptors_address,
                    count,
                    entry_pc,
                    (key0, key1, key2, key3),
                    cookie,
                    entry_trap,
                )


def _u32(value: int) -> int:
    return value & MASK32


def _u64(value: int) -> int:
    return value & MASK64


def _rotate_left_64(value: int, count: int) -> int:
    count &= 63
    value &= MASK64
    if count == 0:
        return value
    return ((value << count) | (value >> (64 - count))) & MASK64


def _rotate_right_64(value: int, count: int) -> int:
    return _rotate_left_64(value, -count)


def _mix64(value: int) -> int:
    value = _u64(value)
    value ^= value >> 30
    value = _u64(value * 0xBF58476D1CE4E5B9)
    value ^= value >> 27
    value = _u64(value * 0x94D049BB133111EB)
    return _u64(value ^ (value >> 31))


def _xtea_encrypt(block: tuple[int, int], key: tuple[int, int, int, int]) -> tuple[int, int]:
    left, right = block
    total = 0
    for _ in range(32):
        mixed = _u32((_u32(right << 4) ^ (right >> 5)) + right)
        left = _u32(left + (mixed ^ _u32(total + key[total & 3])))
        total = _u32(total + 0x9E3779B9)
        mixed = _u32((_u32(left << 4) ^ (left >> 5)) + left)
        right = _u32(right + (mixed ^ _u32(total + key[(total >> 11) & 3])))
    return left, right


def _xtea_decrypt(block: tuple[int, int], key: tuple[int, int, int, int]) -> tuple[int, int]:
    left, right = block
    total = 0xC6EF3720
    for _ in range(32):
        mixed = _u32((_u32(left << 4) ^ (left >> 5)) + left)
        right = _u32(right - (mixed ^ _u32(total + key[(total >> 11) & 3])))
        total = _u32(total - 0x9E3779B9)
        mixed = _u32((_u32(right << 4) ^ (right >> 5)) + right)
        left = _u32(left - (mixed ^ _u32(total + key[total & 3])))
    return left, right


def _descriptor_seed(control: ControlState) -> int:
    seed = control.cookie ^ (control.logical_pc << 32) ^ 0x6A09E667F3BCC909
    for index, key_word in enumerate(control.key):
        seed = _mix64(
            seed
            ^ key_word
            ^ _u64(0xBB67AE8584CAA73B * (index + 1))
        )
    return seed


def _descriptor_permutation(control: ControlState) -> list[int]:
    state = _descriptor_seed(control) ^ 0x5BE0CD19137E2179
    permutation = list(range(DESCRIPTOR_BLOCK_COUNT))
    for index in range(DESCRIPTOR_BLOCK_COUNT - 1, 0, -1):
        state = _mix64(state + 0x9E3779B97F4A7C15)
        selected = state % (index + 1)
        permutation[index], permutation[selected] = (
            permutation[selected],
            permutation[index],
        )
    return permutation


def _descriptor_iv(control: ControlState) -> tuple[int, int]:
    mixed = _mix64(_descriptor_seed(control) ^ 0x3C6EF372FE94F82B)
    return _u32(mixed) ^ 0xA54FF53A, _u32(mixed >> 32) ^ 0x510E527F


def _cbc_decrypt(
    ciphertext: bytes,
    key: tuple[int, int, int, int],
    iv: tuple[int, int],
) -> bytes:
    if len(ciphertext) == 0 or len(ciphertext) % 8 != 0:
        raise IntModSolveError("invalid descriptor ciphertext length")
    plaintext = bytearray(len(ciphertext))
    chain_left, chain_right = iv
    for offset in range(0, len(ciphertext), 8):
        cipher_left, cipher_right = struct.unpack_from("<II", ciphertext, offset)
        left, right = _xtea_decrypt((cipher_left, cipher_right), key)
        struct.pack_into(
            "<II",
            plaintext,
            offset,
            left ^ chain_left,
            right ^ chain_right,
        )
        chain_left, chain_right = cipher_left, cipher_right
    return bytes(plaintext)


def _authentication_key(control: ControlState) -> tuple[int, int, int, int]:
    constants = (0x243F6A88, 0x85A308D3, 0x13198A2E, 0x03707344)
    return tuple(
        _u32(control.key[(index + 1) % 4] ^ constants[index] ^ _u32(control.logical_pc * (index + 1)))
        for index in range(4)
    )  # type: ignore[return-value]


def _descriptor_tag(plaintext: bytes, control: ControlState) -> int:
    key = _authentication_key(control)
    state = (
        _u32(control.cookie) ^ 0x9B05688C,
        _u32(control.cookie >> 32) ^ control.logical_pc ^ 0x1F83D9AB,
    )
    for offset in range(0, 56, 8):
        left, right = struct.unpack_from("<II", plaintext, offset)
        state = _xtea_encrypt((state[0] ^ left, state[1] ^ right), key)
    state = _xtea_encrypt((state[0] ^ 56, state[1] ^ 0xA5A5F00D), key)
    return state[0] | (state[1] << 32)


def _descriptor_filler(control: ControlState, contribution: int, index: int) -> int:
    return _mix64(
        _descriptor_seed(control)
        ^ contribution
        ^ _u64(0x1F83D9ABFB41BD6B * (index + 1))
    )


def _validate_operation_fields(
    opcode: int,
    destination: int,
    source: int,
    auxiliary: int,
    rotation: int,
    immediate: int,
) -> None:
    if not 0 <= opcode < len(OPCODE_NAMES):
        raise IntModSolveError("descriptor has an invalid opcode")
    if opcode in (0, 1):
        valid = destination < 5 and source < 5 and rotation < 64 and auxiliary < 3
    elif opcode == 2:
        valid = destination < 5 and auxiliary == 0 and (immediate & 1) == 1
    elif opcode == 3:
        valid = destination < 5 and rotation < 64 and auxiliary <= 1
    elif opcode == 4:
        valid = destination < 5 and source < 5 and destination != source and auxiliary < 3
    elif opcode == 5:
        point = immediate & MASK32
        share = immediate >> 32
        valid = auxiliary < 3 and 0 < point < FIELD_PRIME and share < FIELD_PRIME
    elif opcode == 6:
        valid = auxiliary < 3 and immediate < FIELD_PRIME
    else:
        valid = True
    if not valid:
        raise IntModSolveError("descriptor semantic fields fail validation")


def _decode_descriptor(blob: bytes, control: ControlState) -> dict[str, int]:
    if len(blob) != DESCRIPTOR_SIZE:
        raise IntModSolveError("truncated encrypted descriptor")
    permutation = _descriptor_permutation(control)
    canonical = bytearray(DESCRIPTOR_SIZE)
    for index, stored_index in enumerate(permutation):
        canonical[index * 8 : (index + 1) * 8] = blob[
            stored_index * 8 : (stored_index + 1) * 8
        ]
    plaintext = _cbc_decrypt(bytes(canonical), control.key, _descriptor_iv(control))

    magic, logical_pc = struct.unpack_from("<II", plaintext, 0)
    immediate, contribution = struct.unpack_from("<QQ", plaintext, 8)
    encoded_successor, meta = struct.unpack_from("<II", plaintext, 24)
    if magic != 0x364D5449 or logical_pc != control.logical_pc:
        raise IntModSolveError("descriptor magic or logical PC failed authentication")
    if meta & 0xFFC00000 != 0x2A5 << 22:
        raise IntModSolveError("descriptor metadata marker is invalid")

    opcode = meta & 0x0F
    backend = (meta >> 4) & 0x01
    trap = (meta >> 5) & 0x03
    destination = (meta >> 7) & 0x07
    source = (meta >> 10) & 0x07
    auxiliary = (meta >> 13) & 0x07
    rotation = (meta >> 16) & 0x3F
    if backend >= 2 or trap >= 3 or trap != control.expected_trap:
        raise IntModSolveError("descriptor backend or trap is invalid")
    _validate_operation_fields(
        opcode,
        destination,
        source,
        auxiliary,
        rotation,
        immediate,
    )

    for index in range(3):
        stored_filler = struct.unpack_from("<Q", plaintext, 32 + (index * 8))[0]
        if stored_filler != _descriptor_filler(control, contribution, index):
            raise IntModSolveError("descriptor filler authentication failed")
    stored_tag = struct.unpack_from("<Q", plaintext, 56)[0]
    if stored_tag != _descriptor_tag(plaintext, control):
        raise IntModSolveError("descriptor authentication tag is invalid")

    return {
        "opcode": opcode,
        "destination": destination,
        "source": source,
        "auxiliary": auxiliary,
        "rotation": rotation,
        "immediate": immediate,
        "backend": backend,
        "trap": trap,
        "encoded_successor": encoded_successor,
        "key_contribution": contribution,
    }


def _control_seed(control: ControlState, trap: int, contribution: int) -> int:
    seed = control.cookie ^ contribution
    seed ^= control.logical_pc << 32
    seed ^= _u64(trap * 0xD6E8FEB86659FD93)
    for index, key_word in enumerate(control.key):
        shifted_key = _u64(key_word << ((index & 1) * 32))
        seed = _mix64(
            seed
            ^ shifted_key
            ^ _u64(0x9E3779B97F4A7C15 * (index + 1))
        )
    return seed


def _successor_mask(control: ControlState, trap: int, contribution: int) -> int:
    mixed = _mix64(_control_seed(control, trap, contribution) ^ 0xA0761D6478BD642F)
    return _u32(mixed) ^ _u32(mixed >> 32)


def _successor_check(
    control: ControlState,
    trap: int,
    contribution: int,
    next_pc: int,
    next_trap: int,
    terminal: bool,
) -> int:
    value = _control_seed(control, trap, contribution)
    value ^= _u64(next_pc * 0x9E3779B185EBCA87)
    value ^= next_trap << 57
    if terminal:
        value ^= 0xE7037ED1A0B428DB
    return _mix64(value) & 0x1FFF


def _advance_control(
    control: ControlState,
    trap: int,
    encoded_successor: int,
    contribution: int,
    descriptor_count: int,
) -> tuple[ControlState, int, int, bool]:
    if trap != control.expected_trap:
        raise IntModSolveError("logical trace observed the wrong trap class")
    clear = _u32(encoded_successor ^ _successor_mask(control, trap, contribution))
    next_pc = clear & 0xFFFF
    next_trap = (clear >> 16) & 0x03
    terminal = bool(clear & 0x00040000)
    stored_check = (clear >> 19) & 0x1FFF
    if next_trap >= 3:
        raise IntModSolveError("successor selects an invalid trap class")
    if terminal:
        valid_pc = next_pc == descriptor_count
    else:
        valid_pc = next_pc < descriptor_count
    if not valid_pc:
        raise IntModSolveError("successor selects an invalid logical PC")
    expected_check = _successor_check(
        control,
        trap,
        contribution,
        next_pc,
        next_trap,
        terminal,
    )
    if stored_check != expected_check:
        raise IntModSolveError("successor authentication check failed")

    seed = _control_seed(control, trap, contribution) ^ encoded_successor
    next_key: list[int] = []
    for index in range(4):
        adjacent = (control.key[index] << 32) | control.key[(index + 1) % 4]
        mixed = _mix64(
            seed
            ^ adjacent
            ^ _u64(0x8EBC6AF09C88C6E3 * (index + 1))
        )
        next_key.append(_u32(mixed) ^ _u32(mixed >> 32))
        seed = _rotate_left_64(_u64(seed + mixed), 11 + (index * 7))
    cookie = _mix64(
        seed
        ^ control.cookie
        ^ contribution
        ^ _u64(encoded_successor << 17)
    )
    advanced = ControlState(
        next_pc,
        tuple(next_key),  # type: ignore[arg-type]
        cookie,
        next_trap,
    )
    return advanced, next_pc, next_trap, terminal


def _extract_from_image(elf: ElfImage, image: DescriptorImage) -> Trace:
    table = elf.read_virtual(
        image.descriptors_address,
        image.count * DESCRIPTOR_SIZE,
    )
    control = ControlState(
        image.entry_pc,
        image.initial_key,
        image.initial_cookie,
        image.entry_trap,
    )
    visited: set[int] = set()
    operations: list[Operation] = []
    for _ in range(image.count):
        if control.logical_pc in visited:
            raise IntModSolveError("logical descriptor chain contains a cycle")
        visited.add(control.logical_pc)
        offset = control.logical_pc * DESCRIPTOR_SIZE
        decoded = _decode_descriptor(table[offset : offset + DESCRIPTOR_SIZE], control)
        advanced, next_pc, next_trap, terminal = _advance_control(
            control,
            decoded["trap"],
            decoded["encoded_successor"],
            decoded["key_contribution"],
            image.count,
        )
        operations.append(
            Operation(
                logical_pc=control.logical_pc,
                next_pc=next_pc,
                next_trap=next_trap,
                terminal=terminal,
                **decoded,
            )
        )
        control = advanced
        if terminal:
            break
    else:
        raise IntModSolveError("logical descriptor chain does not terminate")

    trace = Trace(image.count, image.entry_pc, tuple(operations))
    _validate_trace(trace)
    return trace


def _validate_trace(trace: Trace) -> None:
    if not (1 <= trace.descriptor_count <= MAX_DESCRIPTOR_COUNT):
        raise IntModSolveError("trace descriptor count is invalid")
    if not trace.operations:
        raise IntModSolveError("logical trace is empty")
    if trace.operations[0].logical_pc != trace.entry_pc:
        raise IntModSolveError("trace entry PC is inconsistent")
    seen: set[int] = set()
    for index, operation in enumerate(trace.operations):
        if operation.logical_pc in seen:
            raise IntModSolveError("trace visits a logical PC more than once")
        seen.add(operation.logical_pc)
        _validate_operation_fields(
            operation.opcode,
            operation.destination,
            operation.source,
            operation.auxiliary,
            operation.rotation,
            operation.immediate,
        )
        if index + 1 < len(trace.operations):
            if operation.terminal:
                raise IntModSolveError("trace terminates before its last operation")
            if operation.next_pc != trace.operations[index + 1].logical_pc:
                raise IntModSolveError("trace successor PCs are inconsistent")
    final = trace.operations[-1]
    if not final.terminal or final.next_pc != trace.descriptor_count:
        raise IntModSolveError("trace does not have a valid terminal successor")
    if final.opcode != 7:
        raise IntModSolveError("terminal descriptor is not FINISH")
    if not any(operation.opcode == 5 for operation in trace.operations):
        raise IntModSolveError("trace contains no finite-field evaluations")
    if not any(operation.opcode == 6 for operation in trace.operations):
        raise IntModSolveError("trace contains no finite-field comparisons")


def extract_trace(binary: Path | str) -> Trace:
    """Locate the descriptor image and recover its authenticated logical path."""

    elf = ElfImage(binary)
    traces: list[Trace] = []
    fingerprints: set[tuple[int, tuple[int, ...]]] = set()
    for image in elf.descriptor_image_candidates():
        try:
            trace = _extract_from_image(elf, image)
        except IntModSolveError:
            continue
        fingerprint = (
            trace.descriptor_count,
            tuple(operation.logical_pc for operation in trace.operations),
        )
        if fingerprint not in fingerprints:
            fingerprints.add(fingerprint)
            traces.append(trace)
    if not traces:
        raise IntModSolveError("could not locate an authenticated descriptor image")
    if len(traces) != 1:
        raise IntModSolveError("ELF contains multiple authenticated descriptor images")
    return traces[0]


def write_trace(trace: Trace, path: Path | str) -> None:
    destination = Path(path)
    try:
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(
            json.dumps(trace.to_dict(), indent=2, sort_keys=True) + "\n",
            encoding="utf-8",
        )
    except OSError as error:
        raise IntModSolveError(f"cannot write trace: {destination}") from error


def read_trace(path: Path | str) -> Trace:
    source = Path(path)
    try:
        value = json.loads(source.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise IntModSolveError(f"cannot read trace: {source}") from error
    if not isinstance(value, dict):
        raise IntModSolveError("trace root must be an object")
    return Trace.from_dict(value)


def _interpolate(points: list[int], values: list[int]) -> list[int]:
    if len(points) == 0 or len(points) != len(values):
        raise IntModSolveError("finite-field system is empty or unbalanced")
    if len(set(points)) != len(points):
        raise IntModSolveError("finite-field points are not distinct")
    count = len(points)
    matrix: list[list[int]] = []
    for point, value in zip(points, values):
        if not 0 < point < FIELD_PRIME or not 0 <= value < FIELD_PRIME:
            raise IntModSolveError("finite-field value is out of range")
        power = 1
        row: list[int] = []
        for _ in range(count):
            row.append(power)
            power = (power * point) % FIELD_PRIME
        row.append(value)
        matrix.append(row)

    for column in range(count):
        pivot = next(
            (row for row in range(column, count) if matrix[row][column] != 0),
            None,
        )
        if pivot is None:
            raise IntModSolveError("finite-field interpolation matrix is singular")
        matrix[column], matrix[pivot] = matrix[pivot], matrix[column]
        inverse = pow(matrix[column][column], -1, FIELD_PRIME)
        matrix[column] = [
            (entry * inverse) % FIELD_PRIME for entry in matrix[column]
        ]
        for row in range(count):
            if row == column:
                continue
            factor = matrix[row][column]
            if factor == 0:
                continue
            matrix[row] = [
                (left - (factor * right)) % FIELD_PRIME
                for left, right in zip(matrix[row], matrix[column])
            ]
    return [matrix[index][count] for index in range(count)]


def _field_targets(trace: Trace) -> tuple[list[int], list[int]]:
    pending: dict[int, tuple[int, int]] = {}
    points: list[int] = []
    targets: list[int] = []
    for operation in trace.operations:
        if operation.opcode == 5:
            if operation.auxiliary in pending:
                raise IntModSolveError("field scratch lane was overwritten before comparison")
            point = operation.immediate & MASK32
            first_share = operation.immediate >> 32
            pending[operation.auxiliary] = (point, first_share)
        elif operation.opcode == 6:
            try:
                point, first_share = pending.pop(operation.auxiliary)
            except KeyError as error:
                raise IntModSolveError("field comparison has no matching evaluation") from error
            points.append(point)
            targets.append((first_share + operation.immediate) % FIELD_PRIME)
    if pending:
        raise IntModSolveError("field trace ends with unmatched evaluations")
    return points, targets


def recover_flag(trace: Trace) -> bytes:
    """Interpolate the target state and invert the recovered ARX operations."""

    _validate_trace(trace)
    points, targets = _field_targets(trace)
    coefficients = _interpolate(points, targets)
    if any(coefficient > 0xFF for coefficient in coefficients):
        raise IntModSolveError("interpolated coefficients are not bytes")
    transformed = bytes(coefficients)
    if len(transformed) == 0 or len(transformed) % 8 != 0:
        raise IntModSolveError("transformed state is not a whole number of words")
    words = list(struct.unpack(f"<{len(transformed) // 8}Q", transformed))

    for operation in reversed(trace.operations):
        if operation.opcode == 0:
            words[operation.destination] = _u64(
                words[operation.destination]
                - _rotate_left_64(words[operation.source], operation.rotation)
            )
        elif operation.opcode == 1:
            words[operation.destination] ^= _rotate_left_64(
                words[operation.source],
                operation.rotation,
            )
        elif operation.opcode == 2:
            inverse = pow(operation.immediate, -1, 1 << 64)
            words[operation.destination] = _u64(words[operation.destination] * inverse)
        elif operation.opcode == 3:
            words[operation.destination] = _rotate_right_64(
                words[operation.destination],
                operation.rotation,
            )
        elif operation.opcode == 4:
            destination = operation.destination
            source = operation.source
            words[destination], words[source] = words[source], words[destination]

    padded = struct.pack(f"<{len(words)}Q", *words)
    padding_length = padded[-1]
    if padding_length == 0 or padding_length >= len(padded):
        raise IntModSolveError("recovered state has invalid padding")
    if padded[-padding_length:] != bytes([padding_length]) * padding_length:
        raise IntModSolveError("recovered state padding is inconsistent")
    flag = padded[:-padding_length]
    if not flag:
        raise IntModSolveError("recovered flag is empty")
    return flag


def check_flag(binary: Path | str, flag: bytes) -> None:
    target = Path(binary).resolve()
    try:
        completed = subprocess.run(
            [str(target)],
            input=flag + b"\n",
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
            timeout=15,
        )
    except (OSError, subprocess.TimeoutExpired) as error:
        raise IntModSolveError("could not execute player binary for verification") from error
    if completed.returncode != 0 or completed.stdout.strip() != b"Correct":
        detail = completed.stderr.decode("utf-8", errors="replace").strip()
        suffix = f": {detail}" if detail else ""
        raise IntModSolveError(f"recovered flag was rejected by player binary{suffix}")
