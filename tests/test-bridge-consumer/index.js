import { logger } from "@levilamina";
import { bridge, setTimeout } from "@runtime";

const ID_ADD = "bridge-demo:add";
const ID_ECHO = "bridge-demo:echo";
const ID_THROW = "bridge-demo:throw";
const ID_RETURN_FN = "bridge-demo:returnFunction";
const ID_MUTATE = "bridge-demo:mutate";
const ID_CALL_REMOTE = "bridge-demo:callRemote";
const ID_SERVICE = "bridge-demo:service";
const ID_UNEXPORT = "bridge-demo:unexport";

const ID_CONSUMER_MUL = "bridge-demo:consumerMul";

let passed = 0;
let failed = 0;

function formatError(e) {
  if (e && e.message) {
    return String(e.message);
  }
  return String(e);
}

function test(name, fn) {
  try {
    fn();
    passed++;
    logger.info("[bridge-demo] PASS " + name);
  } catch (e) {
    failed++;
    logger.error("[bridge-demo] FAIL " + name + ": " + formatError(e));
  }
}

function assert(cond, msg) {
  if (!cond) {
    throw new Error(msg || "assertion failed");
  }
}

function assertEqual(actual, expected, msg) {
  if (!Object.is(actual, expected)) {
    throw new Error((msg || "assertEqual") + ": expected " + String(expected) + ", got " + String(actual));
  }
}

function assertThrows(fn, msgPart) {
  let err = null;
  try {
    fn();
  } catch (e) {
    err = e;
  }
  assert(err !== null, "expected an exception");
  if (msgPart) {
    const text = formatError(err);
    assert(text.indexOf(msgPart) >= 0, "unexpected error message: " + text);
  }
  return err;
}

function runTests() {
  test("has / imports missing", () => {
    assertEqual(bridge.has(ID_ADD), true);
    assertEqual(bridge.has("bridge-demo:missing"), false);
    assertEqual(bridge.imports("bridge-demo:missing"), null);
  });

  test("function call", () => {
    const add = bridge.imports(ID_ADD);
    assert(add !== null);
    assertEqual(typeof add, "function");
    assertEqual(add(2, 3), 5);
    assertEqual(add("a", "b"), "ab");
  });

  test("structured clone roundtrip", () => {
    const echo = bridge.imports(ID_ECHO);
    const input = {
      num: 42,
      str: "hello",
      bool: true,
      nil: null,
      undef: undefined,
      big: 12345678901234567890n,
      arr: [1, "two", { three: 3 }],
      date: new Date(1700000000000),
      re: /ab+c/gi,
      map: new Map([
        ["k", 1],
        [2, "v"],
      ]),
      set: new Set([1, "x"]),
    };
    const out = echo(input);
    assert(out !== input, "returned object must be a copy");
    assert(out.arr !== input.arr, "nested array must be a copy");
    assertEqual(out.num, 42);
    assertEqual(out.str, "hello");
    assertEqual(out.bool, true);
    assertEqual(out.nil, null);
    assertEqual(out.undef, undefined);
    assertEqual(out.big, 12345678901234567890n);
    assertEqual(out.arr[1], "two");
    assertEqual(out.arr[2].three, 3);
    assert(out.date instanceof Date, "date type");
    assertEqual(out.date.getTime(), 1700000000000);
    assert(out.re instanceof RegExp, "regexp type");
    assertEqual(out.re.source, "ab+c");
    assertEqual(out.re.flags, "gi");
    assert(out.map instanceof Map, "map type");
    assertEqual(out.map.get("k"), 1);
    assertEqual(out.map.get(2), "v");
    assert(out.set instanceof Set, "set type");
    assertEqual(out.set.has(1), true);
    assertEqual(out.set.has("x"), true);
  });

  test("argument is a copy", () => {
    const mutate = bridge.imports(ID_MUTATE);
    const arg = { a: 1 };
    const ret = mutate(arg);
    assertEqual(arg.mutated, undefined);
    assertEqual(ret.mutated, true);
  });

  test("object proxy methods", () => {
    const service = bridge.imports(ID_SERVICE);
    assert(service !== null);
    assertEqual(service.$isDestroyed(), false);
    assertEqual(service.add(5), 5);
    assertEqual(service.add(3), 8);
    assertEqual(service.get(), 8);
    assertEqual(service.info().count, 8);
    assertThrows(() => service.missing, "does not exist");
    assertThrows(() => service.count, "is not a function");
    assertThrows(() => service.fail(), "An exception occurred while the bridge was calling the remote");
  });

  test("remote function errors", () => {
    const throwFn = bridge.imports(ID_THROW);
    assertThrows(() => throwFn(), "An exception occurred while the bridge was calling the remote");

    const returnFn = bridge.imports(ID_RETURN_FN);
    assertThrows(() => returnFn(), "An exception occurred while the bridge was calling the remote");

    const add = bridge.imports(ID_ADD);
    assertThrows(() => add(() => 1, 2), "Failed to serialize argument");
  });

  test("reverse call", () => {
    const callRemote = bridge.imports(ID_CALL_REMOTE);
    assertEqual(callRemote(ID_CONSUMER_MUL, 6, 7), 42);
    assertEqual(callRemote("bridge-demo:missing"), null);
  });

  test("export validation", () => {
    assertThrows(() => bridge.exports("", () => 1), "cannot be empty");
    assertThrows(() => bridge.exports("bridge-demo:badArray", []), "Array / Promise / Proxy");
    assertThrows(() => bridge.exports("bridge-demo:badPromise", Promise.resolve(1)), "Array / Promise / Proxy");
    assertThrows(() => bridge.exports("bridge-demo:badProxy", new Proxy({}, {})), "Array / Promise / Proxy");
    assertThrows(() => bridge.exports("bridge-demo:badPrimitive", 42), "Unsupported type");
    assertThrows(() => bridge.exports(ID_ADD, () => 1), "already used by another engine");

    bridge.exports("bridge-demo:consumerTemp", () => 1);
    assertThrows(() => bridge.exports("bridge-demo:consumerTemp", () => 2), "already in use");
    assertEqual(bridge.unexport("bridge-demo:consumerTemp"), true);
    assertEqual(bridge.unexport("bridge-demo:consumerTemp"), false);
    assertEqual(bridge.unexport("bridge-demo:missing"), false);
  });

  test("unexport lifecycle", () => {
    const echo = bridge.imports(ID_ECHO);
    const service = bridge.imports(ID_SERVICE);
    const unexport = bridge.imports(ID_UNEXPORT);
    assertEqual(echo.$isDestroyed(), false);
    assertEqual(service.$isDestroyed(), false);

    assertEqual(unexport(ID_ECHO), true);
    assertEqual(bridge.has(ID_ECHO), false);
    assertEqual(bridge.imports(ID_ECHO), null);
    const echoErr = assertThrows(() => echo({}), "unexported");
    assertEqual(echoErr.name, "ReferenceError");
    assertEqual(echo.$isDestroyed(), true);

    assertEqual(unexport(ID_SERVICE), true);
    assertEqual(bridge.has(ID_SERVICE), false);
    const serviceErr = assertThrows(() => service.get(), "unexported");
    assertEqual(serviceErr.name, "ReferenceError");
    assertEqual(service.$isDestroyed(), true);
  });

  test("cannot unexport other engine's export", () => {
    assertEqual(bridge.unexport(ID_ADD), false);
    assertEqual(bridge.has(ID_ADD), true);
  });

  logger.info("[bridge-demo] SUMMARY passed=" + passed + " failed=" + failed);
}

export default class Entry {
  onLoad() {
    logger.info("bridge-demo-consumer loaded");
  }

  onEnable() {
    bridge.exports(ID_CONSUMER_MUL, (a, b) => a * b);
    logger.info("bridge-demo-consumer enabled");
    setTimeout(runTests, 100);
  }

  onDisable() {
    bridge.unexport(ID_CONSUMER_MUL);
    logger.info("bridge-demo-consumer disabled");
  }
}
