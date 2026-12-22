import { logger } from "@levilamina";
import { bridge } from "@runtime";

const ID_ADD = "bridge-demo:add";
const ID_ECHO = "bridge-demo:echo";
const ID_THROW = "bridge-demo:throw";
const ID_RETURN_FN = "bridge-demo:returnFunction";
const ID_MUTATE = "bridge-demo:mutate";
const ID_CALL_REMOTE = "bridge-demo:callRemote";
const ID_SERVICE = "bridge-demo:service";
const ID_UNEXPORT = "bridge-demo:unexport";

const exportedIds = [
  ID_ADD,
  ID_ECHO,
  ID_THROW,
  ID_RETURN_FN,
  ID_MUTATE,
  ID_CALL_REMOTE,
  ID_SERVICE,
  ID_UNEXPORT,
];

class Counter {
  constructor() {
    this.count = 0;
  }

  add(n) {
    this.count += n;
    return this.count;
  }

  get() {
    return this.count;
  }

  info() {
    return { count: this.count };
  }

  fail() {
    throw new Error("provider service failure");
  }
}

export default class Entry {
  onLoad() {
    logger.info("bridge-demo-provider loaded");
  }

  onEnable() {
    bridge.exports(ID_ADD, (a, b) => a + b);
    bridge.exports(ID_ECHO, (value) => value);
    bridge.exports(ID_THROW, () => {
      throw new Error("provider boom");
    });
    bridge.exports(ID_RETURN_FN, () => () => 1);
    bridge.exports(ID_MUTATE, (value) => {
      value.mutated = true;
      return value;
    });
    bridge.exports(ID_CALL_REMOTE, (identifier, ...args) => {
      const target = bridge.imports(identifier);
      if (!target) {
        return null;
      }
      return target(...args);
    });
    bridge.exports(ID_SERVICE, new Counter());
    bridge.exports(ID_UNEXPORT, (identifier) => bridge.unexport(identifier));
    logger.info("bridge-demo-provider enabled");
  }

  onDisable() {
    for (const id of exportedIds) {
      bridge.unexport(id);
    }
    logger.info("bridge-demo-provider disabled");
  }
}
