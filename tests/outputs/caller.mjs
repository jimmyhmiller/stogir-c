import { readFileSync } from "node:fs";
import { strict as assert } from "node:assert";

const [arch, ...paths] = process.argv.slice(2);
const cases = readFileSync("cases.bin");
const expected = readFileSync("expected.bin");
const unsigned = x => BigInt.asUintN(64, x);
assert.equal(expected.length, cases.length / 24 * 32);

for (const path of paths) {
    const { instance: { exports: e } } = await WebAssembly.instantiate(readFileSync(path));
    const stack = e.__stack_pointer.value;
    // The host C producer passes addresses as i64 words even on memory32.
    // Put both stores on their own page, well clear of the module's stack.
    e.memory.grow(arch === "wasm64" ? 1n : 1);
    const mem = new DataView(e.memory.buffer);
    const p = mem.byteLength - 16;

    for (let i = 0, j = 0; i < cases.length; i += 24, j += 32) {
        const a = cases.readBigUInt64LE(i);
        const b = cases.readBigUInt64LE(i + 8);
        const n = cases.readBigUInt64LE(i + 16);
        const where = `${path} case ${i / 24} (${a}, ${b}, ${n})`;
        mem.setBigUint64(p, 0x5254545352515556n, true);
        mem.setBigUint64(p + 8, 0xb2b3ffeeddcbaa12n, true);
        const value = e.run_steps(a, b, n);
        const pair = e.write_pair(BigInt(p), BigInt(p + 8), a, b);
        assert.equal(unsigned(value), expected.readBigUInt64LE(j), where);
        assert.equal(unsigned(pair), expected.readBigUInt64LE(j + 8), where);
        assert.equal(BigInt(mem.getUint32(p, true)), expected.readBigUInt64LE(j + 16), where);
        assert.equal(BigInt(mem.getUint16(p + 8, true)), expected.readBigUInt64LE(j + 24), where);
        assert.equal(mem.getUint32(p + 4, true), 0x52545453, where);
        assert.equal(mem.getBigUint64(p + 8, true) >> 16n, 0xb2b3ffeeddcbn, where);
        assert.equal(e.__stack_pointer.value, stack, where);
    }
    console.log(`PASS ${path} (${cases.length / 24} inputs)`);
}
