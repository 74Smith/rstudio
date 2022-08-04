/*
 * WorkbenchNewSessionDialog.java
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package org.rstudio.studio.client.workbench;

import com.google.gwt.aria.client.Roles;
import com.google.gwt.user.client.ui.HTMLPanel;
import com.google.gwt.user.client.ui.VerticalPanel;
import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.js.JsObject;
import org.rstudio.core.client.theme.res.ThemeStyles;
import org.rstudio.core.client.widget.DecorativeImage;
import org.rstudio.core.client.widget.DirectoryChooserTextBox;
import org.rstudio.core.client.widget.FieldSetWrapperPanel;
import org.rstudio.core.client.widget.FormLabel;
import org.rstudio.core.client.widget.LayoutGrid;
import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.core.client.widget.ProgressIndicator;
import org.rstudio.core.client.widget.ProgressOperationWithInput;
import org.rstudio.core.client.widget.TextBoxWithButton;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.RVersionsInfo;
import org.rstudio.studio.client.application.ui.RVersionSelectWidget;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;
import org.rstudio.studio.client.launcher.ui.LauncherUi;
import org.rstudio.studio.client.projects.ProjectOpener;
import org.rstudio.studio.client.projects.model.OpenProjectParams;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;

import com.google.gwt.core.client.GWT;
import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import com.google.gwt.event.logical.shared.ValueChangeEvent;
import com.google.gwt.event.logical.shared.ValueChangeHandler;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.HorizontalPanel;
import com.google.gwt.user.client.ui.Label;
import com.google.gwt.user.client.ui.RadioButton;
import com.google.gwt.user.client.ui.Widget;

public class WorkbenchNewSessionDialog extends ModalDialog<WorkbenchNewSessionDialog.Result>
{
   public class Result
   {
      public Result(boolean isProject, String directory, RVersionSpec rVersion, LaunchSpec launchSpec)
      {
         isProject_ = isProject;
         directory_ = directory;
         rVersion_ = rVersion;
         launchSpec_ = launchSpec;
      }
      
      public boolean isProject() { return isProject_; }
      public String getDirectory() { return directory_; }
      public RVersionSpec getRVersion() { return rVersion_; }
      public LaunchSpec getLaunchSpec() { return launchSpec_; }
      
      private final boolean isProject_;
      private final String directory_;
      private final RVersionSpec rVersion_;
      private final LaunchSpec launchSpec_;
   }

   
   public WorkbenchNewSessionDialog(
            WorkbenchContext workbenchContext,
            ProjectOpener projectOpener,
            String jobName,
            OperationWithInput<Result> operation,
            UserPrefs prefs)
   {
      super("New R Session", Roles.getDialogRole(), operation);
      workbenchContext_ = workbenchContext;
      projectOpener_ = projectOpener;
      userPrefs_ = prefs;
      jobName_ = jobName;
      setOkButtonCaption("Start");
      
      // if this session is launcher-based, then all sessions are launcher-based
      // and we need to prompt for launcher arguments when starting a new session
      launcherSessions_ = RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLauncherSession();
   }

   @Override
   protected Widget createMainWidget() 
   {
      HorizontalPanel container = new HorizontalPanel();
      VerticalPanel innerContainer = new VerticalPanel();
      DecorativeImage image = new DecorativeImage(RESOURCES.workbenchNewSessionLogo());
      image.addStyleName(RESOURCES.styles().image());
      container.add(image);
      
      Styles styles = RESOURCES.styles();
      grid_ = new LayoutGrid(3, 2);
      grid_.setCellSpacing(6);
      innerContainer.setStylePrimaryName(styles.mainWidget());
  
      // start within
      Label startWithinLabel = new Label("Start within:");
      startWithinLabel.addStyleName(styles.paddedCaption());
      grid_.setWidget(0, 0, startWithinLabel);
      FieldSetWrapperPanel<HorizontalPanel> startWithinPanel = 
            new FieldSetWrapperPanel<>(new HorizontalPanel(), startWithinLabel);
      startWithinPanel.setStylePrimaryName(styles.startWithinGroup());

      final String kStartWithinGroup = "StartWithin";
      projectRadioButton_ = new RadioButton(kStartWithinGroup, "Project"); 
      workingDirRadioButton_ = new RadioButton(kStartWithinGroup, "Directory");
      currentWorkingDirRadioButton_ = new RadioButton(kStartWithinGroup, "Current Directory");
    
      if (workbenchContext_.isProjectActive())
      {
         // set styles to control spacing between the buttons
         projectRadioButton_.addStyleName(styles.firstRadioButton());
         workingDirRadioButton_.addStyleName(styles.firstRadioButton());
         
         // add buttons to panel
         startWithinPanel.add(projectRadioButton_);
         startWithinPanel.add(workingDirRadioButton_);
         startWithinPanel.add(currentWorkingDirRadioButton_);
         projectRadioButton_.setValue(true);
      }
      else
      {
         // set styles to control spacing between the buttons
         workingDirRadioButton_.addStyleName(styles.firstRadioButton());
         currentWorkingDirRadioButton_.addStyleName(styles.firstRadioButton());
         
         // add buttons to panel
         startWithinPanel.add(workingDirRadioButton_);
         startWithinPanel.add(currentWorkingDirRadioButton_);
         startWithinPanel.add(projectRadioButton_);
         workingDirRadioButton_.setValue(true);
      }
      
      startWithinPanel.addStyleName(styles.leftPaddedWidget());
      grid_.setWidget(0, 1, startWithinPanel);
      
      // working dir ui
      workingDirChooser_ = new DirectoryChooserTextBox(null,
            ElementIds.TextBoxButtonId.PRO_NEW_SESSION_DIR,
            null,
            RStudioGinjector.INSTANCE.getFileDialogs(), 
            RStudioGinjector.INSTANCE.getRemoteFileSystemContext());
      workingDirLabel_ = new FormLabel("Directory:", workingDirChooser_.getTextBox());
      workingDirChooser_.addValueChangeHandler(new ValueChangeHandler<String>(){
         @Override
         public void onValueChange(ValueChangeEvent<String> event)
         {
            if (!isCurrentWorkingDir())
               defaultWorkingDir_ = event.getValue();
         }
      });
      workingDirChooser_.addStyleName(styles.leftPaddedWidget());
      
      if (!workbenchContext_.isProjectActive())
      {  
         // get the current value of the default working dir setting
         // if we cannot fetch the settings (perhaps from network failure)
         // simply use the old behavior (current working directory of this session)
         if (userPrefs_ != null) {
            defaultWorkingDir_ = userPrefs_.initialWorkingDirectory().getValue();
            if (StringUtil.isNullOrEmpty(defaultWorkingDir_))
               defaultWorkingDir_ = RStudioGinjector.INSTANCE.getSession().getSessionInfo().getInitialWorkingDir();
         }
         else
            defaultWorkingDir_ = workbenchContext_.getCurrentWorkingDir().getPath();
         
         workingDirChooser_.setText(defaultWorkingDir_);
      }
      else    
         workingDirChooser_.setText(workbenchContext_.getDefaultWorkingDir().getPath());
      
      // project ui
      projectChooser_ = new ProjectChooserTextBox();
      projectLabel_ = new FormLabel("Project:", projectChooser_.getTextBox());
      projectChooser_.addStyleName(styles.leftPaddedWidget());
      if (workbenchContext_.isProjectActive())
         projectChooser_.setText(workbenchContext_.getActiveProjectDir().getPath());
      else
         projectChooser_.setText("");
      
      // update context ui
      manageContextUI();
      projectRadioButton_.addValueChangeHandler(contextChangedHandler_);
      workingDirRadioButton_.addValueChangeHandler(contextChangedHandler_);
      currentWorkingDirRadioButton_.addValueChangeHandler(contextChangedHandler_);

      // r version
      if (workbenchContext_.getRVersionsInfo().isMultiVersion())
      {
         rVersionSelector_ = new RVersionSelectWidget(
               RVersionSelectWidget.ExternalLabel,
               ElementIds.SelectWidgetId.R_VER_WB_NEW_SES_DIA,
               workbenchContext_.getRVersionsInfo().getAvailableRVersions(),
               false,
               false,
               false);
         rVersionSelector_.addStyleName(styles.versionSelectWidget());

         grid_.setWidget(2, 0, new FormLabel("R version:", rVersionSelector_.getListBox()));
         grid_.setWidget(2, 1, rVersionSelector_);

         // set default R version
         updateDefaultRVersion(true);
      }
      
      innerContainer.add(grid_);
      container.add(innerContainer);
      
      // launcher parameters
      if (launcherSessions_)
      {
         Label launcherLabel = new Label("Workbench Job Options");
         launcherLabel.addStyleName(styles.header());
         innerContainer.add(launcherLabel);
         HTMLPanel launcherPanel = new HTMLPanel("<div>Loading...</div>");
         innerContainer.add(launcherPanel);
         
         // load the Javascript for launcher-specific job options UI
         LauncherUi.load(() -> {
            LaunchInput input = new LaunchInput();
            input.default_names = new String[]{jobName_};
            input.launch_spec = getCurrentLaunchParams();
            input.show_clusters = "interactive";

            // currently only allow creation of Jupyter sessions from the homepage
            input.workbenches = new String[]{"RStudio"};
   
            // override UI styles to match Gwt (versus default bootstrap)
            LauncherUiOptions options = new LauncherUiOptions();
            options.fieldset_class = styles.fieldset();
            options.form_group_class = styles.spaced();
            options.input_addon_class = styles.inputaddon();
            options.input_hint_class = styles.inputhint();
            options.input_hint_error_class = styles.inputhint() + " " + styles.inputerror();
            options.job_name_label = "Session Name";
            options.job_name_placeholder = "New Session";
            options.label_class = "gwt-Label" + " " + styles.labelwidth();
            options.link_label_class = "rstudio-HyperlinkLabel" + " " +
               ThemeStyles.INSTANCE.handCursor() + " " + styles.linktweaks();
            options.select_class = "gwt-ListBox";
            options.show_legend = false;
            options.table_layout = true;
            options.textbox_class = "gwt-TextBox";
            options.textbox_error_class = "gwt-TextBox " + styles.inputerror();

            launcherUi_ = LauncherUi.launcherUi(launcherPanel.getElement(), "../..", input, options);
         });
      }
      return container;
   }
   
   private static LaunchSpec getCurrentLaunchParams()
   {
      JsObject launchParams =
            RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLaunchParameters();
      return AdaptObject.asLaunchSpec(launchParams);
   }

   @Override
   protected Result collectInput() 
   {
      return new Result(isProject(), getDirectory(), getRVersion(), getLaunchSpec());
   }
   
   @Override
   protected boolean validate(Result input) 
   {
      if (input.isProject() && StringUtil.isNullOrEmpty(input.getDirectory()))
      {
         RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
               "No Project Selected", 
               "You must specify a project to start the new session within.");
         return false;
      }
      else if (launcherSessions_ && input.getLaunchSpec() == null)
      {
         RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
               "Workbench Job Options Incomplete",
               "You must specify Workbench Job options for the new session.");
         return false;
      }
      else
      {
         return true;
      }
   }
   
   
   private boolean isProject()
   {
      return projectRadioButton_.getValue();
   }
   
   private boolean isCurrentWorkingDir()
   {
      return currentWorkingDirRadioButton_.getValue();
   }
   
   private String getDirectory()
   {
      return isProject() ? projectChooser_.getText() :
                           workingDirChooser_.getText();
   }
   
   private RVersionSpec getRVersion()
   {
      if (rVersionSelector_ == null)
         return null;

      return rVersionSelector_.getRVersion();
   }
   
   private LaunchSpec getLaunchSpec()
   {
      if (launcherUi_ == null)
      {
         // not using launcher or launcher UI hasn't completed loading
         return null;
      }
      
      return launcherUi_.getLaunchSpec();
   }

   private ValueChangeHandler<Boolean> contextChangedHandler_ =
         new ValueChangeHandler<Boolean>() {
            @Override
            public void onValueChange(ValueChangeEvent<Boolean> event) {

               // manage visibility of context UI
               manageContextUI();
               updateDefaultRVersion(false);
            }
   };

   private void manageContextUI()
   {
      if (isProject())
      {
         grid_.setWidget(1, 0, projectLabel_);
         grid_.setWidget(1, 1, projectChooser_);
      }
      else
      {
         grid_.setWidget(1, 0, workingDirLabel_);
         grid_.setWidget(1, 1, workingDirChooser_);
         
         // control whether or not the chooser is available based on
         // which directory mode we are in (default or current)
         // current working dir cannot be changed
         boolean enableSelection = !isCurrentWorkingDir();
         workingDirChooser_.setEnabled(enableSelection);
         
         // toggle the directory specified in the textbox between the default working dir
         // and the current working dir based on which button is selected
         // note that the defaultWorkingDir_ variable changes when the user selects their own directory
         if (enableSelection)
         {
            workingDirChooser_.setText(defaultWorkingDir_);
         }
         else
         {
            workingDirChooser_.setText(workbenchContext_.getCurrentWorkingDir().getPath());
         }
      }
   }
   
   private void updateDefaultRVersion(boolean initial)
   {
      if (rVersionSelector_ == null)
         return;
      
      final  RVersionsInfo rVersions = workbenchContext_.getRVersionsInfo();
      if (isProject() && 
          (getDirectory().length()) > 0 &&
          rVersions.getRestoreProjectRVersion())
      {
         // short circuit for initial default R version
         // (since we already know it for projects based
         // on the current R version)
         if (initial)
         {
            // use current R version
            rVersionSelector_.setRVersion(
                RVersionSpec.create(rVersions.getRVersion(),
                                    rVersions.getRVersionHome(),
                                    rVersions.getRVersionLabel())
            );  
         }
         else
         {
            // lookup version for this project
            RStudioGinjector.INSTANCE.getServer().getProjectRVersion(
               getDirectory(), new SimpleRequestCallback<RVersionSpec>() {
                  @Override
                  public void onResponseReceived(RVersionSpec rVersion)
                  {
                     // use default if none found
                     if (rVersion.getVersion().length() == 0)
                     {
                        rVersion = RVersionSpec.create(
                              rVersions.getDefaultRVersion(),
                              rVersions.getDefaultRVersionHome(),
                              rVersions.getDefaultRVersionLabel());
                     }
                     
                     // set the version
                     rVersionSelector_.setRVersion(rVersion);
                  }
               });
         }
      }
      else
      {
         // use default R version
         rVersionSelector_.setRVersion(
               RVersionSpec.create(rVersions.getDefaultRVersion(),
                                   rVersions.getDefaultRVersionHome(),
                                   rVersions.getDefaultRVersionLabel())
         );
      }
   }
   
   private final WorkbenchContext workbenchContext_;
   private UserPrefs userPrefs_;
   private final ProjectOpener projectOpener_;
   
   private LayoutGrid grid_;
   private RVersionSelectWidget rVersionSelector_;
   private RadioButton projectRadioButton_;
   private RadioButton workingDirRadioButton_;
   private RadioButton currentWorkingDirRadioButton_;
   private FormLabel projectLabel_;
   private ProjectChooserTextBox projectChooser_;
   private FormLabel workingDirLabel_;
   private DirectoryChooserTextBox workingDirChooser_;
   
   private String defaultWorkingDir_ = "~";
   private final boolean launcherSessions_;
   private LauncherUi launcherUi_;
   private final String jobName_;
   
   private class ProjectChooserTextBox extends TextBoxWithButton 
   {
      public ProjectChooserTextBox()
      {
         super(null, "", "Browse...", null, true, null);
         
         addClickHandler(
         new ClickHandler() {

            @Override
            public void onClick(ClickEvent event) 
            {
               // determine default location
               String defaultLocation = "~";
               if (getText().length() > 0)
               {
                  defaultLocation = FileSystemItem.createDir(getText())
                                                   .getParentPathString();
               }
               
               projectOpener_.showOpenProjectDialog(
                   RStudioGinjector.INSTANCE.getRemoteFileSystemContext(),
                   RStudioGinjector.INSTANCE.getServer(),
                   defaultLocation,
                   ProjectOpener.PROJECT_TYPE_FILE, 
                   false, 
                   new ProgressOperationWithInput<OpenProjectParams>() {

                     @Override
                     public void execute(
                           OpenProjectParams input,
                           ProgressIndicator indicator) {
                        
                        indicator.onCompleted();
                        if (input != null)
                        {
                           setText(input.getProjectFile().getParentPathString());
                           updateDefaultRVersion(false);
                        }
                     }
                      
                   });
               
            }
            
         });
      }
      
   }
   
   interface Styles extends CssResource
   {
      String mainWidget();
      String paddedCaption();
      String firstRadioButton();
      String leftPaddedWidget();
      String versionSelectWidget();
      String image();
      String fieldset();
      String spaced();
      String inputaddon();
      String inputhint();
      String linktweaks();
      String labelwidth();
      String inputerror();
      String header();
      String startWithinGroup();
   }
  
   interface Resources extends ClientBundle
   {
      @Source("WorkbenchNewSessionDialog.css")
      Styles styles();
      
      ImageResource workbenchNewSessionLogo();
   }
   
   static Resources RESOURCES = GWT.create(Resources.class);
   public static void ensureStylesInjected()
   {
      RESOURCES.styles().ensureInjected();
   }

}
