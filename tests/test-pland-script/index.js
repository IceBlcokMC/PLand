import { eventBus, logger } from "@levilamina";
import { AbilitiesIndex } from "@minecraft";
import { landRegistry, LandRole } from "@pland";

// 由本脚本开启飞行的玩家 / Players whose fly was granted by this script
const flying = new Set();

// 进入领地时授予飞行 / Grant fly when a player enters a land
function grantFly(ev) {
  // 已有飞行能力的玩家（如创造模式）不做处理 / Skip players who can already fly (e.g. creative mode)
  if (ev.player.canUseAbility(AbilitiesIndex.MayFly)) {
    return;
  }

  const land = landRegistry.getLandById(ev.landId);
  if (!land) {
    return;
  }

  // 管理员、主人、成员可获得飞行；非成员玩家与非玩家实体（Actor）跳过
  // Admins, owners and members get fly; skip non-members and non-player actors
  if (land.getEffectiveRole(ev.player.uuid) === LandRole.Actor) {
    return;
  }

  ev.player.setAbility(AbilitiesIndex.MayFly, true);
  flying.add(ev.player.uuid);
  ev.player.sendMessage("进入领地，你可以飞行了");
}

// 离开领地或断开连接时收回飞行 / Revoke fly when a player leaves a land or disconnects
function revokeFly(player) {
  // 仅收回由本脚本开启的飞行；生存 / 冒险模式下才收回，避免覆盖创造模式的飞行
  // Only revoke fly granted by this script, and only in survival / adventure mode to keep creative fly intact
  if (flying.has(player.uuid) && (player.isSurvival || player.isAdventure)) {
    player.setAbility(AbilitiesIndex.MayFly, false);
    flying.delete(player.uuid);
    player.sendMessage("离开领地，飞行能力已收回");
  }
}

export default class Entry {
  onLoad() {
    logger.info("land-fly loaded");
  }

  onEnable() {
    logger.info("land-fly enabled");

    eventBus.subscribe("PlayerEnterLandEvent", (ev) => grantFly(ev));
    eventBus.subscribe("PlayerLeaveLandEvent", (ev) => revokeFly(ev.player));
    eventBus.subscribe("PlayerDisconnectEvent", (ev) => revokeFly(ev.player));
  }

  onDisable() {
    logger.info("land-fly disabled");
  }
}
