import { eventBus, logger, LogLevel } from "@levilamina";
import { AbilitiesIndex, Player } from "@minecraft";
import { LandRegistry, LandRole } from "@pland";

export default class Entry {
  onLoad() {
    logger.setLevel(LogLevel.Debug);
    logger.info("onLoad called");
  }

  onEnable() {
    logger.info("onEnable called");

    example_LandFly();
  }

  onDisable() {
    logger.info("onDisable called");
  }
}

function example_LandFly() {
  let flying = new Set();
  eventBus.subscribe("PlayerEnterLandEvent", (ev) => {
    if (!ev.player.canUseAbility(AbilitiesIndex.MayFly)) {
      let land = LandRegistry.getLandById(ev.landId);
      if (!land) {
        return;
      }
      const role = land.getEffectiveRole(ev.player.uuid);
      if (role === LandRole.Actor) {
        return; // only give fly permission to owners, members, and admins
      }

      // if the player can't fly, let them fly
      ev.player.setAbility(AbilitiesIndex.MayFly, true);
      flying.add(ev.player.uuid);
      ev.player.sendMessage("You can now fly!");
    }
  });

  /**
   * @param {Player} player
   */
  function removeFlyPermission(player) {
    if (
      flying.has(player.uuid) &&
      (player.isSurvival || player.isAdventure) // only remove flying if the player is in survival or adventure mode
    ) {
      player.setAbility(AbilitiesIndex.MayFly, false);
      flying.delete(player.uuid);
      return true;
    }
    return false;
  }

  eventBus.subscribe("PlayerLeaveLandEvent", (ev) => {
    if (removeFlyPermission(ev.player))
      ev.player.sendMessage("You can no longer fly!");
  });
  eventBus.subscribe("PlayerDisconnectEvent", (ev) => {
    removeFlyPermission(ev.player);
  });
}
