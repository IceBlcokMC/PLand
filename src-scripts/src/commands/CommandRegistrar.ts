import { commandRegistrar } from "@levilamina";
import initAdminSubCommand from "./sub/AdminSubCommand.js";
import initInfoSubCommand from "./sub/InfoSubCommand.js";

export default function registerAllSubCommands() {
    const cmd = commandRegistrar.getOrCreateCommand("pland");

    initAdminSubCommand(cmd);
    initInfoSubCommand(cmd);
}
