declare module "@minecraft" {
    // 底层未对 Actor 进行绑定独立类，仅 Player 绑定声明了继承关系，故这里声明为接口
    interface Actor {
        readonly dimensionId: DimensionType;

        getPosition(): Vec3;

        teleport(pos: Vec3, dimension: DimensionType): void;
    }

    export class Player implements Actor, jspp_class_builtin_api {
        private constructor();

        $isDestroyed(): boolean;

        static tryGet(uuid: UUID): Player | null;
        static tryGet(realName: string): Player | null;

        /** 玩家是否是操作员 (OP) */
        readonly isOperator: boolean;

        /** 玩家语言代码 */
        readonly localeCode: string;

        /** 玩家 XUID */
        readonly xuid: string;

        /** 玩家 UUID */
        readonly uuid: string;

        /** 玩家真实名字 */
        readonly realName: string;

        /** 玩家是否处于生存模式 */
        readonly isSurvival: boolean;

        /** 玩家是否处于冒险模式 */
        readonly isAdventure: boolean;

        /** 玩家是否处于创造模式 */
        readonly isCreative: boolean;

        /** 玩家是否处于旁观模式 */
        readonly isSpectator: boolean;

        /** 玩家是否在飞行 */
        readonly isFlying: boolean;

        /** 玩家是否在潜行 */
        readonly isSneaking: boolean;

        /** 玩家是否在睡觉 */
        readonly isSleeping: boolean;

        sendMessage(fmt: string, ...args: any): void;

        sendToast(title: string, content: string): void;

        setAbility(ability: AbilitiesIndex, value: boolean): void;

        canUseAbility(ability: AbilitiesIndex): boolean;

        readonly dimensionId: DimensionType;

        getPosition(): Vec3;

        teleport(pos: Vec3, dimension: DimensionType): void;
    }
}
