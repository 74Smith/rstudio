declare abstract class LauncherControl {
    make(options: LauncherUIOptions): HTMLElement;
    abstract create(column: HTMLElement, group: HTMLElement): void;
    abstract label(): string;
    private formControl;
    protected uiOptions: LauncherUIOptions;
    protected controlId: string;
    onChange?: (value: string) => void;
}
declare class ImageControl extends LauncherControl {
    readonly images: Array<Image>;
    readonly defaultImage: string;
    readonly allowUnknown: boolean;
    readonly lastUsedImage: string | undefined;
    constructor(images: Array<Image>, defaultImage: string, allowUnknown: boolean, lastUsedImage: string | undefined);
    create(column: HTMLElement, group: HTMLElement): void;
    buildSelect(): void;
    showImageList(): void;
    buildInput(): void;
    buildFixed(): void;
    value(): string;
    set(value: string, add: boolean): void;
    label(): string;
    clear(): void;
    select: HTMLSelectElement;
    input: HTMLInputElement;
    group: HTMLElement;
    fixed: string;
}
interface PlacementConstraint {
    name: string;
    value?: string;
}
interface ResourceLimit {
    type: string;
    value?: string;
    defaultValue?: string;
    maxValue?: string;
}
interface ResourceProfile {
    name: string;
    displayName?: string;
    limits: Array<ResourceLimit>;
    queue?: string;
    placementConstraints?: Array<PlacementConstraint>;
}
interface SessionLang {
    name: string;
    available: boolean;
}
interface WorkbenchDefaults {
    default_cluster: string;
    default_image: string;
    lang?: SessionLang;
}
interface WorkbenchInfo {
    supports_interactive_sessions: boolean;
    supports_adhoc_jobs: boolean;
}
interface Image {
    image: string;
    workbenches: Map<string, WorkbenchInfo>;
}
interface Cluster {
    name: string;
    type: string;
    placementConstraints: Array<PlacementConstraint>;
    queues: Array<string>;
    defaultQueue?: string;
    images: Array<Image>;
    resourceLimits: Array<ResourceLimit>;
    supportsContainers: boolean;
    defaultImage: string;
    allowUnknownImages: boolean;
    resourceProfiles: Array<ResourceProfile>;
    workbenches: Map<string, WorkbenchInfo>;
}
interface Version {
    major: number;
    minor: number;
}
interface InfoResult {
    clusters: Cluster[];
    result: boolean;
    version: Version;
    workbenches: Record<string, WorkbenchDefaults>;
}
interface InternalError {
    category: string;
    code: number;
    location: string;
    message: string;
}
interface ServerError {
    code: number;
    error: InternalError;
    message: string;
}
interface ErrorResult {
    error: ServerError;
}
interface OAuthClient {
    startAuthCodeFlow(): Promise<string>;
}
interface DatabricksInstance {
    name: string;
    display_name?: string;
    url: string;
    authenticated: boolean;
    oauth_client?: OAuthClient;
}
interface SnowflakeAccount {
    accountId: string;
    authenticated: boolean;
    role: string;
    display_name?: string;
    oauth_client?: OAuthClient;
}
declare enum ShowClusterType {
    All = "all",
    Interactive = "interactive",
    NonInteractive = "non-interactive"
}
interface LaunchInput {
    default_names: Array<string>;
    launch_spec: LaunchSpec | null;
    show_clusters: ShowClusterType;
    workbenches: Array<string>;
    show_workbenches: Boolean;
    aws_roles?: Array<string>;
    default_aws_role?: string | null;
    databricks_instances?: Array<DatabricksInstance>;
    default_databricks_instance?: string | null;
    last_used_container_images?: Record<string, string>;
    snowflake_accounts?: Array<SnowflakeAccount>;
    default_snowflake_account?: string | null;
}
interface LaunchSpec {
    cluster: string;
    container_image: string;
    default_image: string;
    container_images: string[];
    placement_constraints: Array<PlacementConstraint>;
    queues: Array<string>;
    name: string;
    resource_limits: Array<ResourceLimit>;
    resource_profile?: string;
    aws_role?: string;
    databricks_instance?: string;
    snowflake_account?: string;
    snowflake_role?: string;
}
interface LauncherUIOptions {
    fieldset_class: string;
    form_group_class: string;
    input_addon_class: string;
    input_hint_class: string;
    input_hint_error_class: string;
    job_name_label: string;
    job_name_placeholder: string;
    label_class: string;
    link_label_class: string;
    select_class: string;
    show_legend: boolean;
    table_layout: boolean;
    textbox_class: string;
    textbox_error_class: string;
}
declare class LimitInput {
    readonly input: HTMLInputElement;
    readonly hint: HTMLElement;
    readonly uiOptions: LauncherUIOptions;
    readonly limit: ResourceLimit;
    readonly units: string;
    constructor(input: HTMLInputElement, hint: HTMLElement, uiOptions: LauncherUIOptions, limit: ResourceLimit, units: string);
    formatNumber(num: string): string;
    clearHint(): void;
    showError(error: string): void;
    validateInput(): boolean;
    resourceLimit(): ResourceLimit;
    value(): string;
    set(value: string): void;
}
declare class QueueControl extends LauncherControl {
    readonly queues: Array<string>;
    readonly defaultQueue: string;
    constructor(queues: Array<string>, defaultQueue?: string);
    create(column: HTMLElement, group: HTMLElement): void;
    value(): string;
    set(value: string): void;
    label(): string;
    select: HTMLSelectElement;
}
declare class PlacementControl extends LauncherControl {
    readonly name: string;
    readonly values: Array<string>;
    constructor(name: string, values: Array<string>);
    label(): string;
    create(column: HTMLElement, group: HTMLElement): void;
    constraint(): PlacementConstraint;
    set(value: string): void;
    enable(): void;
    disable(): void;
    select: HTMLSelectElement;
    input: HTMLInputElement;
}
declare class ResourceControl extends LauncherControl {
    readonly limit: ResourceLimit;
    constructor(limit: ResourceLimit);
    resourceUnits(limitType: string): string;
    label(): string;
    create(column: HTMLElement, group: HTMLElement): void;
    value(): ResourceLimit;
    set(value: string): void;
    input: LimitInput;
}
declare class LabeledFormControl {
    readonly uiOptions: LauncherUIOptions;
    constructor(uiOptions: LauncherUIOptions, labelText: string);
    addControl(controlElement: HTMLElement): void;
    private static idSafeString;
    private static idFromLabel;
    host: HTMLDivElement;
    private groupTable;
    private row;
    private controlParent;
    readonly controlId: string;
}
declare class ResourceProfileControl extends LauncherControl {
    readonly profiles: Array<ResourceProfile>;
    constructor(profiles: Array<ResourceProfile>);
    label(): string;
    create(column: HTMLElement, group: HTMLElement): void;
    isCustom(): boolean;
    profile(): string;
    limits(): Array<ResourceLimit>;
    queue(): string | null;
    constraints(): Array<PlacementConstraint>;
    set(value: string): void;
    select: HTMLSelectElement;
}
declare class DatabricksInstanceControl {
    readonly defaultInstance: string | null;
    constructor(instances: DatabricksInstance[], defaultInstance: string | null);
    make(options: LauncherUIOptions): HTMLElement;
    isNone(): boolean;
    instance(): DatabricksInstance | null;
    private onTriggerSignIn;
    private restyle;
    private setError;
    private instances;
    private button;
    private span;
    private error;
    private select;
    onChange: () => void;
}
declare const IDENTIFIER_REGEX: RegExp;
declare const isQuotedIdentifier: (identifier: string) => boolean;
declare const toValidIdentifier: (identifier: string) => string;
declare class SnowflakeAccountControl {
    readonly defaultAccount: string | null;
    constructor(accounts: SnowflakeAccount[], defaultAccount: string | null);
    make(options: LauncherUIOptions): HTMLElement;
    isNone(): boolean;
    account(): SnowflakeAccount | null;
    extractRoleFromScope(scope: string): string;
    private onTriggerSignIn;
    private restyle;
    private setError;
    private accounts;
    private button;
    private span;
    private error;
    private select;
    onChange: () => void;
}
declare class LauncherUI {
    readonly host: HTMLElement;
    readonly rpcUrlPrefix: string | (() => Promise<string>);
    readonly input: LaunchInput;
    uiOptions?: LauncherUIOptions;
    private onLaunchSpecModified;
    private onUiRender;
    private sessionPrereqs;
    constructor(host: HTMLElement, rpcUrlPrefix: string | (() => Promise<string>), input: LaunchInput, uiOptions?: LauncherUIOptions);
    canStartSession(): boolean;
    initialize(): Promise<void>;
    setOnLaunchSpecModified(value: (spec: LaunchSpec) => void): void;
    setOnUiRender(value: (info: InfoResult, uiOptions: LauncherUIOptions) => void): void;
    renderError(error: ServerError): void;
    renderUI(info: InfoResult, uiOptions: LauncherUIOptions): void;
    hasCollection(collection: Array<any>): boolean;
    populateAvailableClusters(workbench: string): void;
    showClusterOptions(index: number): void;
    getLaunchSpec(): LaunchSpec;
    getWorkbench(): string;
    setJobName(name: string): void;
    getJobName(): string;
    resuming(): boolean;
    options: HTMLElement;
    workbench: HTMLSelectElement;
    cluster: HTMLSelectElement;
    awsRole: HTMLSelectElement;
    databricksInstance: DatabricksInstanceControl;
    snowflakeAccount: SnowflakeAccountControl;
    name: HTMLInputElement;
    limits: Array<ResourceControl>;
    constraints: Array<PlacementControl>;
    queue: QueueControl;
    image: ImageControl;
    info: InfoResult;
    availableClusters: Array<Cluster>;
    resourceProfile: ResourceProfileControl;
    limitElements: Array<LimitInput>;
    constraintControls: Array<PlacementControl>;
}
declare function launcherUi(host: HTMLElement, rpcUrlPrefix: string | (() => Promise<string>), input: LaunchInput, uiOptions?: LauncherUIOptions): LauncherUI;
