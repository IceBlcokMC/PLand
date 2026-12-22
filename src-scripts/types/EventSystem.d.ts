import type {
    CancellableMixin,
    Event,
    PlayerChatEvent,
    PlayerDieEvent,
    PlayerDisconnectEvent,
    PlayerJoinEvent,
    PlayerRespawnEvent,
} from "@levilamina";
import type { Player } from "@minecraft";
import type {
    ScriptEvent,
    ConfigReloadEvent,
    LandRecycleEvent,
    LandResizedEvent,
    LandStateChangedEvent,
    MemberChangedEvent,
    MembersClearedEvent,
    OwnerChangedEvent,
    LandOwnershipChangedEvent,
    LandRefundFailedEvent,
    PlayerApplyLandRangeChangeBeforeEvent,
    PlayerApplyLandRangeChangeAfterEvent,
    PlayerBuyLandBeforeEvent,
    PlayerBuyLandAfterEvent,
    PlayerChangeLandMemberBeforeEvent,
    PlayerChangeLandMemberAfterEvent,
    PlayerChangeLandNameBeforeEvent,
    PlayerChangeLandNameAfterEvent,
    PlayerDeleteLandBeforeEvent,
    PlayerDeleteLandAfterEvent,
    PlayerLeaseLandEvent,
    PlayerEnterLandEvent,
    PlayerLeaveLandEvent,
    PlayerRenewLandEvent,
    PlayerRequestChangeLandRangeBeforeEvent,
    PlayerRequestChangeLandRangeAfterEvent,
    PlayerRequestCreateLandEvent,
    PlayerTransferLandBeforeEvent,
    PlayerTransferLandAfterEvent,
} from "@pland";

declare type _EventMapping = {
    // minecraft
    ["PlayerJoinEvent"]: PlayerJoinEvent;
    ["PlayerDisconnectEvent"]: PlayerDisconnectEvent;
    ["PlayerDieEvent"]: PlayerDieEvent;
    ["PlayerRespawnEvent"]: PlayerRespawnEvent;
    ["PlayerChatEvent"]: PlayerChatEvent;

    // land
    ["ScriptEvent"]: ScriptEvent;
    ["ConfigReloadEvent"]: ConfigReloadEvent;
    ["LandRecycleEvent"]: LandRecycleEvent;
    ["LandResizedEvent"]: LandResizedEvent;
    ["LandStateChangedEvent"]: LandStateChangedEvent;
    ["MemberChangedEvent"]: MemberChangedEvent;
    ["MembersClearedEvent"]: MembersClearedEvent;
    ["OwnerChangedEvent"]: OwnerChangedEvent;
    ["LandOwnershipChangedEvent"]: LandOwnershipChangedEvent;
    ["LandRefundFailedEvent"]: LandRefundFailedEvent;
    ["PlayerApplyLandRangeChangeBeforeEvent"]: PlayerApplyLandRangeChangeBeforeEvent;
    ["PlayerApplyLandRangeChangeAfterEvent"]: PlayerApplyLandRangeChangeAfterEvent;
    ["PlayerBuyLandBeforeEvent"]: PlayerBuyLandBeforeEvent;
    ["PlayerBuyLandAfterEvent"]: PlayerBuyLandAfterEvent;
    ["PlayerChangeLandMemberBeforeEvent"]: PlayerChangeLandMemberBeforeEvent;
    ["PlayerChangeLandMemberAfterEvent"]: PlayerChangeLandMemberAfterEvent;
    ["PlayerChangeLandNameBeforeEvent"]: PlayerChangeLandNameBeforeEvent;
    ["PlayerChangeLandNameAfterEvent"]: PlayerChangeLandNameAfterEvent;
    ["PlayerDeleteLandBeforeEvent"]: PlayerDeleteLandBeforeEvent;
    ["PlayerDeleteLandAfterEvent"]: PlayerDeleteLandAfterEvent;
    ["PlayerLeaseLandEvent"]: PlayerLeaseLandEvent;
    ["PlayerEnterLandEvent"]: PlayerEnterLandEvent;
    ["PlayerLeaveLandEvent"]: PlayerLeaveLandEvent;
    ["PlayerRenewLandEvent"]: PlayerRenewLandEvent;
    ["PlayerRequestChangeLandRangeBeforeEvent"]: PlayerRequestChangeLandRangeBeforeEvent;
    ["PlayerRequestChangeLandRangeAfterEvent"]: PlayerRequestChangeLandRangeAfterEvent;
    ["PlayerRequestCreateLandEvent"]: PlayerRequestCreateLandEvent;
    ["PlayerTransferLandBeforeEvent"]: PlayerTransferLandBeforeEvent;
    ["PlayerTransferLandAfterEvent"]: PlayerTransferLandAfterEvent;
};

declare module "@levilamina" {
    export class Event implements jspp_class_builtin_api {
        protected constructor();

        $isDestroyed(): boolean;

        getId(): string;
    }

    interface CancellableMixin {
        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;
    }

    /**
     * @param event 事件对象(此对象仅当前回调可用，超出作用域使用将会抛出异常)
     */
    export type Listener<T extends Event> = (event: T) => void;

    export type ListenerId = bigint;

    export enum EventPriority {
        Highest,
        High,
        Normal,
        Low,
        Lowest,
    }

    interface EventBusAPI {
        subscribe<T extends keyof _EventMapping>(
            eventName: T,
            callback: Listener<_EventMapping[T]>,
            priority?: EventPriority,
        ): optional<ListenerId>;

        unsubscribe(id: ListenerId | number): boolean;

        emit(event: Event): void;

        emitTo(event: Event, pluginName: string): void;
    }

    export const eventBus: EventBusAPI;

    export class PlayerJoinEvent extends Event implements CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;
        setCancelled(cancelled: boolean): void;
        cancel(): void;

        readonly player: Player;
    }
    export class PlayerDisconnectEvent extends Event {
        private constructor();

        readonly player: Player;
    }
    export class PlayerDieEvent extends Event {
        private constructor();

        readonly player: Player;
    }
    export class PlayerRespawnEvent extends Event {
        private constructor();

        readonly player: Player;
    }
    export class PlayerChatEvent extends Event implements CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;
        setCancelled(cancelled: boolean): void;
        cancel(): void;

        readonly player: Player;

        message: string;
    }
}

declare module "@pland" {
    /**
     * 脚本事件(用于脚本引擎之间的通信)
     * @note 此事件基于 structuredClone 进行分发载荷，每个引擎访问 data 得到的均为副本
     * @note 所有监听方统一用 ScriptEvent 监听脚本事件，内部自行根据 type 区分具体事件
     */
    export class ScriptEvent<T = any> extends Event implements CancellableMixin {
        /**
         * @param type 事件类别(脚本之间的事件名在 eventBus 均为 ScriptEvent，type 用于区分具体的事件)
         * @param data 事件数据(structuredClone 后分发于事件总线)
         * @note
         */
        constructor(type: string, data: T);

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        /** 发布此事件的插件名称 */
        readonly pluginName: string;

        /** 此事件的类别 */
        readonly type: string;

        /**
         * 事件数据(每次访问均通过 structuredClone 获取独立副本)
         * @note 当事件的发送方引擎关闭后，data 将为 null
         */
        readonly data: T | null;

        /**
         * 更新事件数据快照
         * @param newData 新数据
         *
         * @note 仅允许发布此事件的引擎调用
         * @note 更新仅替换事件内部保存的数据快照，不会修改此前通过 data 获取的副本
         * @note 更新不会通知其它引擎，需重新发布事件才能让监听方收到新事件
         */
        updateData(newData: T): void;
    }

    interface LandEventMixin {
        readonly land: Land;
    }

    export class ConfigReloadEvent extends Event {
        private constructor();
    }

    export class LandRecycleEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly reason: LandRecycleReason;
    }

    export class LandResizedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        /**
         * @warning 此对象只读，不可修改
         */
        readonly newRange: LandAABBView;
    }

    export class LandStateChangedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly oldState: LeaseState;
        readonly newState: LeaseState;
    }

    export class MemberChangedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly target: UUID;
        readonly isAdd: boolean;
    }

    export class MembersClearedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;
    }

    export class OwnerChangedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly oldOwner: UUID;
        readonly newOwner: UUID;
    }

    export class LandOwnershipChangedEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly oldKind: LandOwnershipKind;
        readonly newKind: LandOwnershipKind;
    }

    export class LandRefundFailedEvent extends Event implements LandEventMixin {
        constructor(land: Land, target: UUID, amount: bigint | number);

        readonly land: Land;

        readonly targetPlayer: UUID;

        readonly refundAmount: bigint;
    }

    /**
     * 领地范围调整结算信息(plain object，每次访问均生成新副本)
     */
    export interface LandResizeSettlement {
        /** 新范围对应的总价 */
        readonly newTotalPrice: bigint;

        /** 结算类型 */
        readonly type: LandResizeSettlementType;

        /** 差额(始终为正) */
        readonly amount: bigint;
    }

    /**
     * 玩家申请调整领地范围事件(结算前)
     * @note 此事件可取消，取消后将中止本次范围调整
     */
    export class PlayerApplyLandRangeChangeBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        /** 发起此次范围调整的玩家 */
        readonly player: Player;

        /**
         * 调整后的新范围
         * @warning 此对象只读，不可修改
         */
        readonly newRange: LandAABBView;

        /** 本次范围调整的结算信息 */
        readonly resizeSettlement: LandResizeSettlement;
    }

    /**
     * 玩家申请调整领地范围事件(结算后)
     */
    export class PlayerApplyLandRangeChangeAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        /** 发起此次范围调整的玩家 */
        readonly player: Player;

        /**
         * 调整后的新范围
         * @warning 此对象只读，不可修改
         */
        readonly newRange: LandAABBView;

        /** 本次范围调整的结算信息 */
        readonly resizeSettlement: LandResizeSettlement;
    }

    /**
     * 玩家购买领地事件(结算前)
     * @note 此事件可取消，取消后将中止本次购买
     */
    export class PlayerBuyLandBeforeEvent extends Event implements CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly player: Player;

        readonly landType: LandType;

        /** 应付金额(修改后以新金额结算) */
        payMoney: bigint;
    }

    /**
     * 玩家购买领地事件(结算后)
     */
    export class PlayerBuyLandAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly payMoney: bigint;
    }

    /**
     * 玩家修改领地成员事件(生效前)
     * @note 此事件可取消，取消后将中止本次修改
     */
    export class PlayerChangeLandMemberBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        readonly player: Player;

        /** 被操作的成员 */
        readonly target: UUID;

        /** true 为添加，false 为移除 */
        readonly isAdd: boolean;
    }

    /**
     * 玩家修改领地成员事件(生效后)
     */
    export class PlayerChangeLandMemberAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly target: UUID;

        /** true 为添加，false 为移除 */
        readonly isAdd: boolean;
    }

    /**
     * 玩家修改领地名称事件(生效前)
     * @note 此事件可取消，取消后将中止本次修改
     */
    export class PlayerChangeLandNameBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        readonly player: Player;

        /** 新名称(修改后以新名称生效) */
        newName: string;
    }

    /**
     * 玩家修改领地名称事件(生效后)
     */
    export class PlayerChangeLandNameAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly newName: string;
    }

    /**
     * 玩家删除领地事件(删除前)
     * @note 此事件可取消，取消后将中止本次删除
     */
    export class PlayerDeleteLandBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        readonly player: Player;
    }

    /**
     * 玩家删除领地事件(删除后)
     */
    export class PlayerDeleteLandAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;
    }

    /**
     * 玩家租赁领地事件
     */
    export class PlayerLeaseLandEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly payMoney: bigint;

        /** 租赁天数 */
        readonly days: number;
    }

    /**
     * 玩家进入领地事件
     */
    export class PlayerEnterLandEvent extends Event {
        private constructor();

        readonly player: Player;

        readonly landId: LandID;
    }

    /**
     * 玩家离开领地事件
     */
    export class PlayerLeaveLandEvent extends Event {
        private constructor();

        readonly player: Player;

        readonly landId: LandID;
    }

    /**
     * 玩家续租领地事件
     */
    export class PlayerRenewLandEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly payMoney: bigint;

        /** 本次续租的天数 */
        readonly days: number;
    }

    /**
     * 玩家请求调整领地范围事件(结算前)
     * @note 此事件可取消，取消后将中止本次请求
     */
    export class PlayerRequestChangeLandRangeBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        readonly player: Player;
    }

    /**
     * 玩家请求调整领地范围事件(结算后)
     */
    export class PlayerRequestChangeLandRangeAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;
    }

    /**
     * 玩家请求创建领地事件
     */
    export class PlayerRequestCreateLandEvent extends Event {
        private constructor();

        readonly player: Player;

        readonly type: LandType;
    }

    /**
     * 玩家转让领地事件(生效前)
     * @note 此事件可取消，取消后将中止本次转让
     */
    export class PlayerTransferLandBeforeEvent extends Event implements LandEventMixin, CancellableMixin {
        private constructor();

        readonly isCancelled: boolean;

        setCancelled(cancelled: boolean): void;

        cancel(): void;

        readonly land: Land;

        readonly player: Player;

        /** 新领地主(空 UUID 表示将领地设为无主) */
        readonly newOwner: UUID;
    }

    /**
     * 玩家转让领地事件(生效后)
     */
    export class PlayerTransferLandAfterEvent extends Event implements LandEventMixin {
        private constructor();

        readonly land: Land;

        readonly player: Player;

        readonly newOwner: UUID;
    }
}
