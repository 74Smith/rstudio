import { LaunchSpec, LauncherUIOptions } from 'launcher/launcher_model';

export class LaunchSpecModifiedEvent extends Event {
  public spec: LaunchSpec;

  constructor(spec: LaunchSpec) {
    super('launch-spec-modified');
    this.spec = spec;
  }
}

export class UiRenderedEvent extends Event {
  public info: InfoResult;
  public uiOptions: LauncherUIOptions;

  constructor(info: InfoResult, uiOptions: LauncherUIOptions) {
    super('ui-rendered');
    this.info = info;
    this.uiOptions = uiOptions;
  }
}

export class HomepageLauncherUI extends EventTarget {

  public launcher?: LauncherUI;
  
  constructor(
    host: HTMLElement,
    rpcUrlPrefix: string | (() => Promise<string>),
    input: LaunchInput,
    uiOptions?: LauncherUIOptions) {
    super();
    try {
      // new LauncherUI could fail if LauncherUI has, for whatever reason
      // not been put onto the global scope (like during testing)
      this.launcher = new LauncherUI(host, rpcUrlPrefix, input, uiOptions);

      this.launcher.setOnLaunchSpecModified(spec => {
        this.dispatchEvent(new LaunchSpecModifiedEvent(spec));
      });

      this.launcher.setOnUiRender((info, uiOptions) => {
        this.dispatchEvent(new UiRenderedEvent(info, uiOptions));
      });
    } catch (err) {
      /* do nothing */
    }
  }

  initialize() {
    this.launcher?.initialize();
    return this;
  }
}
