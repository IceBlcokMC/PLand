import { CommandRegistrar } from "@levilamina";
import initAdminSubCommand from "./sub/AdminSubCommand.js";
import initInfoSubCommand from "./sub/InfoSubCommand.js";

export default function registerAllSubCommands() {
    const cmd = CommandRegistrar.getOrCreateCommand("pland");

    initAdminSubCommand(cmd);
    initInfoSubCommand(cmd);
}
