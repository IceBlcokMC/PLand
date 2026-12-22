import type { Player } from "@minecraft";

declare module "@pland" {
    export type SelectorId = bigint;

    /**
     * 抽象选区器
     * @note 此类为抽象基类，需要重写并实现 selectNext, tick 函数
     */
    export abstract class AbstractSelector implements jspp_class_builtin_api {
        /**
         * @param player 此选区器绑定的玩家
         */
        constructor(player: Player);

        $isDestroyed(): boolean;

        /**
         * @param player 此选区器绑定的玩家
         * @param bindToolType 绑定的工具类型(玩家使用此工具进行选区)
         */
        constructor(player: Player, bindToolType: string);

        /**
         * 将当前选区器标记为无效
         * @note 调用后 manager 将会移除当前选区器实例
         */
        invalidate(): void;

        /**
         * 判断当前选区器是否有效
         */
        isValid(): boolean;

        /**
         * 获取选区器 ID
         * @note 0 为无效 ID (即未分配 ID)
         * @note ID 由 manager 分配，新创建的选区器 ID 为无效值(0)
         */
        getId(): SelectorId;

        /**
         * 获取绑定的玩家
         */
        getPlayer(): Player | null;

        /**
         * 修改绑定的选区工具
         * @param bindToolType 绑定的选区工具，如果为 null 则不限制选区工具
         */
        setBindToolType(bindToolType: optional<string>): void;

        /**
         * 选择下一个点
         * @param player 绑定的玩家实例
         * @param pos 下一个点位置
         * @note C++ 已处理玩家离线, 选区无效, 工具判定, 防抖等繁琐细节，无需重复处理
         */
        abstract selectNext(player: Player, pos: BlockPos): void;

        /**
         * 心跳函数
         * @note 约 20 tick 调用一次，可以在此函数中进行一些周期性操作
         * @note C++ 已处理玩家离线, 选区无效等繁琐细节，无需重复处理
         */
        abstract tick(): void;
    }

    export interface TwoPointSelectorOptions {
        /**
         * 选区完成后是否渲染范围(默认为 true)
         * 如果 bindDimension 未配置，则默认使用玩家当前维度
         */
        renderBoxOnCompleted?: boolean;

        /**
         * 渲染框颜色(未设置则使用白色)
         * 需要先开启 renderBoxOnCompleted，否则无效
         */
        renderBoxColor?: optional<Color>;

        /**
         * 绑定的维度
         * 此项影响 renderBoxOnCompleted 和 strictDimensionSelection
         */
        bindDimension?: optional<number>;

        /**
         * 严格维度选择(未设置则任意维度均可选点)
         * 此项需要与 bindDimension 一起使用，否则按宽松处理
         */
        strictDimensionSelection?: boolean;

        /** 绑定的工具类型(未设置则任意工具均可选点) */
        bindToolType?: optional<string>;

        /** 主标题文本(留空则不显示) */
        mainTitleText?: optional<string>;

        /** 副标题文本(留空则不显示) */
        subTitleText?: optional<string>;

        /** Actionbar 文本(留空则不显示) */
        actionbarText?: optional<string>;
    }

    /**
     * 两点选区器(通用实现)
     * @note 此类为通用实现，可以处理任意两点的选区，比如线段、对角线、矩形等
     */
    export abstract class TwoPointSelector implements jspp_class_builtin_api {
        constructor(player: Player, options: TwoPointSelectorOptions);

        $isDestroyed(): boolean;

        /** 将当前选区器标记为无效 */
        invalidate(): void;

        /** 判断当前选区是否有效 */
        isValid(): boolean;

        /**
         * 获取选区器 ID
         * @note 0 为无效 ID (即未分配 ID)
         * @note ID 由 manager 分配，新创建的选区器 ID 为无效值(0)
         */
        getId(): SelectorId;

        /** 点1是否有值 */
        point1HasValue(): boolean;

        /** 点2是否有值 */
        point2HasValue(): boolean;

        /** 选区是否完成(点1和点2都有值) */
        isCompleted(): boolean;

        setPoint1(pos: BlockPos): void;
        setPoint2(pos: BlockPos): void;

        getPoint1(): optional<BlockPos>;
        getPoint2(): optional<BlockPos>;

        isRenderBoxOnCompleted(): boolean;
        setRenderBoxOnCompleted(value: boolean): void;

        getRenderBoxColor(): optional<Color>;
        setRenderBoxColor(value: optional<Color>): void;

        getBindDimension(): optional<number>;
        setBindDimension(value: optional<number>): void;

        isStrictDimensionSelection(): boolean;
        setStrictDimensionSelection(value: boolean): void;

        getBindToolType(): optional<string>;
        setBindToolType(value: optional<string>): void;

        getMainTitleText(): optional<string>;
        setMainTitleText(value: optional<string>): void;

        getSubTitleText(): optional<string>;
        setSubTitleText(value: optional<string>): void;

        getActionbarText(): optional<string>;
        setActionbarText(value: optional<string>): void;

        /**
         * 将两个对角点转换为 LandAABB
         * @param canonicalizeInplace 是否原地规范化(p1 < p2)
         */
        toLandAABB(canonicalizeInplace: boolean): optional<LandAABB>;

        /**
         * 当点 1 位置发生变化时触发
         * @param isUpdate true: 点更新, false: 点设置
         */
        abstract onPoint1Changed(pos: BlockPos, isUpdate: boolean): void;

        /**
         * 当点 2 位置发生变化时触发
         * @param isUpdate true: 点更新, false: 点设置
         */
        abstract onPoint2Changed(pos: BlockPos, isUpdate: boolean): void;

        /**
         * 当两点都设置完成时触发
         */
        abstract onCompleted(): void;

        /**
         * 当选区已经处于 Completed 状态时，如果玩家继续触发 selectNext，派生类可借此捕获交互
         * 默认行为：什么都不做
         */
        /* abstract */ onInteractionPostCompleted(player: Player, pos: BlockPos): void;

        getPlayer(): Player | null;
    }

    interface SelectorManagerAPI {
        /**
         * 是否存在指定 ID 的选区器
         */
        hasSelector(selectorId: SelectorId): boolean;

        /**
         * 玩家当前是否正在选区(是否有与此玩家绑定的选区器)
         * @param uuid 玩家 UUID
         */
        isSelectingByUUID(uuid: UUID): boolean;

        /**
         * 玩家当前是否正在选区(是否有与此玩家绑定的选区器)
         * @param player 玩家对象
         */
        isSelectingByPlayer(player: Player): boolean;

        /**
         * 对指定玩家开始选区
         * @param player 玩家对象
         * @param selector 选区器对象
         * @returns 选区器 ID (0 为无效 ID)
         */
        startSelection(player: Player, selector: AbstractSelector | TwoPointSelector): SelectorId;

        /**
         * 停止并销毁指定 ID 的选区器
         * @param id 选区器 ID
         * @note 调用后 manager 会自动调用 selector.invalidate()
         */
        stopSelection(id: SelectorId): void;

        stopSelectionByPlayer(player: Player): void;
        stopSelectionByUUID(uuid: UUID): void;
    }
    export const selectorManager: SelectorManagerAPI;
}
