export class LaunchSpecModifiedEvent extends Event {
  public spec: LaunchSpec

  constructor(spec: LaunchSpec) {
    super('launch-spec-modified');
    this.spec = spec;
  }
}

export class UiRenderEvent extends Event {
  public info: InfoResult
  public uiOptions: LauncherUIOptions

  constructor(info: InfoResult, uiOptions: LauncherUIOptions) {
    super('ui-render');
    this.info = info;
    this.uiOptions = uiOptions;
  }
}

export class HomepageLauncherUI extends EventTarget {

  public launcher: LauncherUI;
  
  constructor(
    host: HTMLElement,
    rpcUrlPrefix: string,
    input: LaunchInput,
    uiOptions?: LauncherUIOptions) {
    super();
    this.launcher = new LauncherUI(host, rpcUrlPrefix, input, uiOptions);

    this.launcher.setOnLaunchSpecModified(spec => {
      this.dispatchEvent(new LaunchSpecModifiedEvent(spec));
    });

    this.launcher.setOnUiRender((info, uiOptions) => {
      this.dispatchEvent(new UiRenderEvent(info, uiOptions));
    });

    this.initialize();
  }

  initialize() {
    this.launcher.initialize();
    return this;
  }
}
