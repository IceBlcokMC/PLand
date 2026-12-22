import type {ModalFormCancelReason, Player} from "@minecraft";

declare module "@levilamina" {
    export type FormCancelReason = optional<ModalFormCancelReason>;

    /**
     * 自定义表单元素的结果值
     * - 输入框、下拉框、步进滑块：string
     * - 开关：number（0 或 1）
     * - 滑块：number
     * - 标题、标签、分割线：null
     */
    export type CustomFormElementResult = variant<[null, number, string]>;
    export type CustomFormResult<T extends Record<string, CustomFormElementResult>> = optional<T>;

    export interface CustomFormResponse<T extends Record<string, CustomFormElementResult>> {
        /** 玩家提交的表单结果，取消时为 null */
        readonly result: CustomFormResult<T>;
        /** 取消原因，正常提交时为 null */
        readonly cancelReason: FormCancelReason;
    }

    type _NoDuplicateKey_<T extends Record<string, any>, K extends string> = K extends keyof T ? never : K;

    export class CustomForm<T extends Record<string, CustomFormElementResult> = {}> implements jspp_class_builtin_api {
        constructor();
        constructor(title: string);

        $isDestroyed(): boolean;

        setTitle(title: string): this;

        setSubmitButton(text: string): this;

        appendHeader(header: string): this;

        appendLabel(label: string): this;

        appendDivider(): this;

        appendInput<K extends string>(
            key: _NoDuplicateKey_<T, K>,
            text: string,
            placeholder: string,
            defaultVal: string,
            tooltip: string
        ): CustomForm<T & { [P in K]: string }>;

        appendToggle<K extends string>(
            key: _NoDuplicateKey_<T, K>,
            text: string,
            defaultVal: boolean,
            tooltip: string
        ): CustomForm<T & { [P in K]: number }>; // true: 1, false: 0

        appendDropdown<K extends string>(
            key: _NoDuplicateKey_<T, K>,
            text: string,
            options: string[],
            defaultVal: number,
            tooltip: string
        ): CustomForm<T & { [P in K]: string }>;

        appendSlider<K extends string>(
            key: _NoDuplicateKey_<T, K>,
            text: string,
            min: number,
            max: number,
            step: number,
            defaultVal: number,
            tooltip: string
        ): CustomForm<T & { [P in K]: number }>;

        appendStepSlider<K extends string>(
            key: _NoDuplicateKey_<T, K>,
            text: string,
            steps: string[],
            defaultVal: number,
            tooltip: string
        ): CustomForm<T & { [P in K]: string }>;

        /**
         * 向玩家发送表单
         * @param player 接收表单的玩家
         * @returns 玩家提交或取消后结算的 Promise
         */
        sendTo(player: Player): Promise<CustomFormResponse<T>>;
    }


    export enum ModalFormSelectedButton {
        Upper = 1,
        Lower = 0,
    }

    export type ModalFormResult = optional<ModalFormSelectedButton>;

    export interface ModalFormResponse {
        /** 玩家选择的按钮，取消时为 null */
        readonly result: ModalFormResult;
        /** 取消原因，正常提交时为 null */
        readonly cancelReason: FormCancelReason;
    }

    export class ModalForm implements jspp_class_builtin_api {
        constructor();

        $isDestroyed(): boolean;

        setTitle(title: string): this;

        setContent(content: string): this;

        setUpperButton(text: string): this;

        setLowerButton(text: string): this;

        /**
         * 向玩家发送表单
         * @param player 接收表单的玩家
         * @returns 玩家提交或取消后结算的 Promise；发送失败时 reject
         */
        sendTo(player: Player): Promise<ModalFormResponse>;
    }


    export type SimpleFormButtonCallback = (player: Player) => void;

    export interface SimpleFormResponse {
        /** 选中的按钮索引，取消时为 -1 */
        readonly index: number;
        /** 取消原因，正常提交时为 null */
        readonly cancelReason: FormCancelReason;
    }

    export class SimpleForm implements jspp_class_builtin_api {
        constructor();

        $isDestroyed(): boolean;

        setTitle(title: string): this;

        setContent(content: string): this;

        appendHeader(header: string): this;

        appendLabel(label: string): this;

        appendDivider(): this;

        /**
         * 追加带图标的按钮
         * @param text 按钮文本
         * @param imageData 图片数据（URL 或路径）
         * @param imageType 图片类型
         * @param callback 按钮级回调，点击该按钮时由加载器调用
         */
        appendButton(
            text: string,
            imageData: string,
            imageType: "url" | "path",
            callback: SimpleFormButtonCallback | null
        ): this;

        /**
         * 追加按钮
         * @param text 按钮文本
         * @param callback 按钮级回调，点击该按钮时由加载器调用
         */
        appendButton(text: string, callback: SimpleFormButtonCallback | null): this;

        /**
         * 向玩家发送表单
         * @param player 接收表单的玩家
         * @returns 玩家选择或取消后结算的 Promise
         */
        sendTo(player: Player): Promise<SimpleFormResponse>;
    }
}
