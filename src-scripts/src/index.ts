import { logger } from "@levilamina";
import { initI18n, tr } from "./i18n/I18n.js";
import registerAllSubCommands from "./commands/CommandRegistrar.js";

export default class Entry implements PluginEntry {
    constructor() {}

    onLoad() {
        logger.debug("pland script logic loading...");

        initI18n();
        logger.debug(tr("debug.load.i18n.loaded"));
    }

    onEnable() {
        registerAllSubCommands();
        logger.debug(tr("debug.enable.command.registered"));
    }

    onDisable() {}
}
