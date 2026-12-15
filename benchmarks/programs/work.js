// Deterministic mixed workload: objects, closures, strings, arrays, regex, JSON.
function Vec(x, y) { this.x = x; this.y = y; }
Vec.prototype.add = function (o) { return new Vec(this.x + o.x, this.y + o.y); };
function objects(n) {
  let v = new Vec(0, 0), s = 0;
  for (let i = 0; i < n; i++) { v = v.add(new Vec(i & 7, (i >> 3) & 7)); s = (s + v.x * 3 + v.y) | 0; }
  return s;
}
function closures(n) {
  const fs = [];
  for (let i = 0; i < 64; i++) fs.push((k) => (k * (i + 1)) ^ i);
  let s = 0;
  for (let i = 0; i < n; i++) s = (s + fs[i & 63](i)) | 0;
  return s;
}
function strings(n) {
  let parts = [];
  for (let i = 0; i < n; i++) parts.push("item" + i + ":" + (i * 7919 % 1000));
  const joined = parts.join(",");
  let count = 0;
  const re = /item(\d+)7:(\d{2})\b/g;
  let m;
  while ((m = re.exec(joined)) !== null) count += m[1].length + m[2].charCodeAt(0);
  return joined.length + count + joined.split("9").length;
}
function arrays(n) {
  const a = [];
  let x = 12345;
  for (let i = 0; i < n; i++) { x = (x * 1103515245 + 12345) & 0x7fffffff; a.push(x % 100000); }
  a.sort((p, q) => p - q);
  let s = 0;
  for (let i = 0; i < a.length; i += 97) s = (s + a[i]) | 0;
  return s + a.map((e) => e >> 3).filter((e) => e & 1).reduce((p, e) => (p + e) | 0, 0);
}
function json(n) {
  let s = 0;
  for (let r = 0; r < n; r++) {
    const o = { id: r, name: "n" + r, tags: ["a", "b", "c" + (r % 10)], nested: { v: r * 1.5, ok: (r & 1) === 0 } };
    const t = JSON.stringify(o);
    const back = JSON.parse(t);
    s = (s + t.length + back.nested.v + back.tags[2].length) | 0;
  }
  return s;
}
function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
function maps(n) {
  const m = new Map();
  for (let i = 0; i < n; i++) m.set("k" + (i % 5000), (m.get("k" + (i % 5000)) || 0) + i);
  let s = 0;
  for (const [k, v] of m) s = (s + v + k.length) | 0;
  return s;
}
const results = [objects(3000000), closures(4000000), strings(200000), arrays(400000), json(150000), fib(27), maps(1500000)];
console.log(results.join(" "));
