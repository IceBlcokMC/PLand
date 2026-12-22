declare module "@levilamina" {
    type NamedTranslateParams = {
        [key: string]: string | any;
    };

    export class I18n implements jspp_class_builtin_api {
        constructor();

        $isDestroyed(): boolean;

        /**
         * Load lang file
         * @param path lang path (lang dir or lang file)
         * @throws if load lang file failed
         */
        load(path: string): void;

        clear(): void;

        get(key: string, localeCode: string): string;

        set(localeCode: string, key: string, value: string): void;

        tr(key: string, params?: NamedTranslateParams): string;
        trl(localeCode: string, key: string, params?: NamedTranslateParams): string;

        static readonly defaultLocaleCode: string;
    }
}
