/*
 * DisplayModel.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { 
  IJob,
  IModel,
  IRecentProject,
  ISession,
  Primitive 
} from './Interface';
import Formatter from './Formatter';
import HomepageClient from './HomepageClient';
import { JupyterLab, JupyterNotebook, VSCode, Positron, RStudio } from './Workbenches';

export default class DisplayModel extends EventTarget {

  // create formatter for computing widths/reformatting values
  private static formatter = new Formatter();
  private static readonly SessionNameTag = 'rstudio-r-session-name';

  public jobs: IJob[] = [];
  public model: IModel;
  public remote?: HomepageClient;

  constructor(rawModel: IModel, remote?: HomepageClient) {
    super();
    this.remote = remote;
    const model = rawModel as IModel;

    // merge shared projects with MRU projects
    for (const project of model.shared_projects) {

      // see if the project already exists--if it does, don't overwrite it, but
      // mark it as shared
      let inMru = false;
      for (const other of model.projects) {
        if (other.id === project.project_id) {
          other.is_shared = true;
          inMru = true;
          break;
        }
      }
      if (inMru) {
        continue;
      }

      // extract project name from directory
      const projectName = project.project_dir.slice(
        project.project_dir.lastIndexOf('/') + 1);

      // ascertain the "last use" time for this project (for shared projects
      // this is the time the project was shared with us)
      let lastUsed = project.shared_at; 
      if (project.share_times) {
        for (const share of project.share_times) {
          if (share.user === model.username) {
            lastUsed = share.time;
            break;
          }
        }
      }

      // add to the projects list; don't fill in formatted properties (we'll do that later)
      model.projects.push({
        canonical_path: project.canonical_path,
        id:             project.project_id,
        original_id:    project.original_project_id,
        is_shared:      true,
        last_used:      lastUsed,
        last_used_today: false,
        created:        project.created,
        name:           projectName,
        display_name:   '',
        last_editor:    'RStudio',
        editors:        ['RStudio'],
        workspace:      null,
        last_r_version: project.last_r_version,
        last_python_version: null,
        launch_parameters: null,
        owner:          project.project_owner,
        path:           project.project_dir, 
        url:            project.url,
        formatted:      new Map<string & keyof IRecentProject, Primitive>(),
        workbenches:      [ RStudio, Positron, VSCode ]
      });
    }

    // merge Jupyter notebooks with projects
    // we only do this if a Jupyter workbench is defined
    // otherwise, we do not want to show notebooks
    if (!!model.workbenches && model.workbenches.find(value => value.startsWith('Jupyter'))) {
      for (const notebook of model.notebooks) {
        model.projects.push({
          canonical_path: notebook.path,
          // Use a unique id for react
          id:             'notebook: ' + notebook.path + '/' + notebook.name,
          original_id:    '',
          is_shared:      false,
          last_used:      notebook.last_used,
          last_used_today: false,
          created:        null,
          name:           notebook.name,
          display_name:   '',
          last_editor:    'JupyterLab',
          editors:        ['JupyterLab'],
          workspace:      null,
          last_r_version: null,
          last_python_version: null,
          launch_parameters: null,
          owner:          'Me',
          path:           notebook.path, 
          url:            '',
          formatted:      new Map<string & keyof IRecentProject, Primitive>(),
          workbenches:      [ JupyterLab, JupyterNotebook ]
        });
      }
    }  

    // sort the projects list for recency
    model.projects.sort((p1, p2) => {
      return p2.last_used - p1.last_used;
    });

    // don't allow list to grow unbounded-- we get a max of 15 MRU projects from
    // the server, but after mixing in shared projects and notebooks we could be left 
    // with a much longer list
    if (model.projects.length > 25) {
      model.projects = model.projects.slice(0, 25);
    }

    // format recent dates
    model.projects ||= [];
    DisplayModel.formatter.apply(model.projects, 'last_used', DisplayModel.formatter.formatTime());
    DisplayModel.formatter.apply(model.projects, 'created', DisplayModel.formatter.formatTime());

    model.recently_published ||= [];

    model.sessions ||= [];
    DisplayModel.formatter.apply(model.sessions, 'last_used', DisplayModel.formatter.formatTime());
    DisplayModel.formatter.apply(model.sessions, 'created', DisplayModel.formatter.formatTime());
    
    model.jobs ||= [];
    DisplayModel.formatter.apply(model.jobs, 'submissionTime', DisplayModel.formatter.formatTime());

    // format session sizes
    DisplayModel.formatter.apply(model.sessions, 'suspend_size', DisplayModel.formatter.formatSize());

    // table of max widths for path (the screen size thresholds are from
    // Bootstrap's media queries); these values are duplicated in the
    // accompanying CSS file to apply a hard limit
    const widthThresholds = [
      // screen size  session width  dir width
      // -----------  -------------  ---------
      [ 1200,          275,           200      ],
      [ 992,           225,           155      ],
      [ 768,           275,           110      ]
    ];

    // format all the displayed paths to fit their containers
    const pathFont = '12px \'Lucida Sans\', \'DejaVu Sans\', \'Lucida Grande\', ' + 
      '\'Segoe UI\', Verdana, Helvetica, sans-serif';
    for (let i = 0; i < widthThresholds.length; i++) {
      // apply this set of widths if it matches the screen size, or if it's
      // the lowest width for which we have sizes
      if (window.innerWidth >= widthThresholds[i][0] ||
          i === (widthThresholds.length - 1)) {
        // format displayed path names in session boxes
        DisplayModel.formatter.apply(model.sessions, 'working_dir', DisplayModel.formatter.formatPath(pathFont, widthThresholds[i][1]));
        DisplayModel.formatter.apply(model.sessions, 'display_name', DisplayModel.formatter.formatPath('bold ' + pathFont, widthThresholds[i][1]));

        // format displayed path names in tables
        DisplayModel.formatter.apply(model.projects, 'path', DisplayModel.formatter.formatPath(pathFont, widthThresholds[i][2]));
        DisplayModel.formatter.apply(model.recently_published, 'appPath', DisplayModel.formatter.formatPath(pathFont, widthThresholds[i][2]));
        break; 
      } 
    }

    // sort published content into apps and reports
    model.published_apps = [];
    model.published_reports = [];
    for (const published of model.recently_published) {

      // heuristic for distinguishing apps from reports
      const ext = published.appPath.slice(published.appPath.lastIndexOf('.') + 1);
      if (ext === 'R' || ext === 'r' || ext.length > 4) {
        // single-file Shiny apps or directories
        model.published_apps.push(published);
      } else {
        // other file extensions
        model.published_reports.push(published);
      }
    }

    // initialize empty job status on all sessions
    // modify session URLs to include launcher argument
    // if the model has launcher_sessions flag and session workbench is RStudio Pro
    for (const session of model.sessions) {
      session.job_status = '';
      session.jobs = session.jobs || [];
      if (model.launcher_sessions && session.workbench === RStudio && session.url) {
        try {
          const url = new URL(session.url);
          url.searchParams.set('launcher', '1');
          session.url = url.toString();
        } catch (err) {
          /* do nothing */
        }
      }
    }

    // filter jobs; remove those which are already represented by sessions
    if (model.jobs) {
      this.jobs = model.jobs.slice();
      model.jobs = model.jobs.filter(job => {
        return !this.bindSessionJob(model, job);
      });
    }

    for (const session of model.sessions) {
      if (!session.jobs.length) { continue; }
      session.jobs.sort((a, b) => new Date(b.submissionTime) > new Date(a.submissionTime) ? 1 : -1);
    }

    // sort jobs into active/completed
    this.sortJobs(model);

    // filter jobs
    this.filterJobs(model);

    // mark presence/absence
    model.has_sessions       = model.sessions.length > 0;
    model.has_projects       = model.projects.length > 0;
    model.has_apps           = model.published_apps.length > 0;
    model.has_reports        = model.published_reports.length > 0;
    model.has_published      = model.has_apps || model.has_reports;

    // shorten commit
    model.short_commit  = model.commit.slice(0, 8);

    // sort sessions according to creation time
    model.sessions.sort((a: ISession, b: ISession) => {
      return a.created - b.created;
    });

    // save processed model
    this.model = model;
  }

  /**
   * Given a project ID, return the project itself, or null if the project ID is unknown.
   */
  public project(projectId: string): IRecentProject | null {
    for (const project of this.model.projects) {
      if (project.id === projectId) {
        return project;
      }
    }
    return null;
  }

  /**
   * Given a session ID, return the session itself, or null if the session ID is unknown.
   */
  public session(sessionId: string): ISession | null{
    for (const session of this.model.sessions) {
      if (session.id === sessionId) {
        return session;
      }
    }
    return null;
  }

  /**
   * Given a model and a job, bind the job to the correct session. Returns true if the job was
   * bound to a session.
   */
  public bindSessionJob(model: IModel, job: IJob): boolean {
    // format date/time from ISO to locale
    job.lastUpdateTime = DisplayModel.formatter.formatISODate()(job.lastUpdateTime);

    // look at each session to find a compatible one
    for (const session of model.sessions) {
      let isSession = false;
      let jobName = '';
      for (const tag of job.tags) {
        if (tag === session.id) {
          // this job is a session!
          isSession = true;

          // push the job into the session's collection
          if (!session.jobs) {
            session.jobs = [];
          }
          session.jobs.push(job);
        } else if (tag.slice(0, DisplayModel.SessionNameTag.length) === DisplayModel.SessionNameTag) {
          // record the name of the job
          jobName = tag.slice(DisplayModel.SessionNameTag.length + 1);
        }
      }
      if (isSession) {
        // it's possible for a session to be associated with multiple jobs. make sure we're not
        // binding the wrong job to the session by checking that we're the most recent job if
        // the session is already bound to a job.
        if (typeof(session.job_start_time) === 'string') {
          const jobDate = new Date(job.submissionTime);
          const sessionDate = new Date(session.job_start_time);
          if (sessionDate > jobDate) {
            // this job was once bound to the session, but the session is now bound to a newer
            // job; bail early.
            return true;
          }
        }

        // copy job status to session
        session.job_status = job.status;
        session.job_id = job.id;
        session.job_start_time = job.submissionTime;
        session.job_name = jobName;

        return true;
      }
    }
    return false;
  }

  public filterJobs(model: IModel): void {
    // filter out jobs that have the 'Finished' status and the 'audited-job:true' tag
    // from the completed jobs list
    model.completed_jobs = model.completed_jobs.filter(job => {
      return !(job.status === 'Finished' && job.tags.includes('pwb-audited-job:true'));
    });
  }

  /**
   * Sort all of the jobs in the display model into active/completed categories.
   */ 
  public sortJobs(model: IModel): void {
    // start with empty arrays
    model.active_jobs = [];
    model.completed_jobs = [];

    for (const job of model.jobs) {
      // ignore this job if it's already represented by an R session
      const session = job.tags.find((s: string) => s === 'rstudio-r-session');
      if (typeof(session) !== 'undefined') {
        continue;
      }

      // A genuine Workbench-managed job will always have at least one tag, so
      // skip those that don't.
      //
      // Note: the Slurm Launcher plugin is known to return duplicate and/or
      // incomplete job entries with no tags under some conditions; skipping
      // those entries here avoids erroneously showing active jobs for pending
      // sessions or completed ones for failed sessions.
      if (job.tags.length === 0) {
        continue;
      }

      // sort into active/completed categories
      switch(job.status) {
      case 'Pending':
      case 'Running':
      case 'Suspended':
        model.active_jobs.push(job);
        break;
      case 'Canceled':
      case 'Failed':
      case 'Finished':
      case 'Killed':
        model.completed_jobs.push(job);
        break;
      }
    }

    // mark presence/absence
    model.has_active_jobs    = model.active_jobs.length > 0;
    model.has_completed_jobs = model.completed_jobs.length > 0;
  }

  /**
       * Given a project ID and the list of possible workbenches, 
       * suggest names for the new session in each (project,workbench) pair.
       */
  public newSessionName(projectId: string,
    workbenches: string[]): string[] {
    // First, find the name of the project (if there is one)
    let base = 'Session';

    const project = this.project(projectId);
    if (project !== null) {
      base = project.name;
    }

    // Tests a name for uniqueness
    const isUnique = (name: string) => {
      // check existing sessions loaded in the model
      for (const session of this.model.sessions) {
        if (name === session.display_name ||
                                      name === session.formatted.get('display_name') ||
                                        name === session.label) {
          return false;
        }
      }
      // check pending sessions queued for launch
      const lastUserActions = this.remote?.getLastUserActions();
      if (!lastUserActions?.size) { return true; }

      const canon = (str: string) => {
        return str.toLowerCase().replace(/\W/g, '');
      };

      for (const pendingSession of lastUserActions.values()) {
        if (pendingSession.sessionName &&
                                      canon(name) === canon(pendingSession.sessionName)) {
          return false;
        }
      }
      return true;
    };

    // Generates a unique suffix if needed
    const generateSuffix = (name: string) => {
      if (isUnique(name)) {
        return name;
      }

      for (let suffix = 2; suffix < 1000; suffix++) {
        const candidate = name + ' ' + suffix;
        if (isUnique(candidate)) {
          return candidate;
        }
      }

      return name;
    };

    if (project !== null) {
      return [ generateSuffix(base) ];
    }
    else {
      // generate a unique name for each possible workbench
      // we only do this when a project is not specified as the other workbench
      // types do not support projects
      const names = [];
      for (const workbench of workbenches) {
        let name = `${workbench} ${base}`;
        if ([ RStudio, Positron ].includes(workbench)) { 
          // perform a translation for RStudio workbench to show
          // "RStudio Pro Session" rather than "RStudio Session"
          // This is for compatibility with existing metadata
          name = `${workbench} Pro ${base}`;
        }
        names.push(generateSuffix(name));
      }

      return names;
    }
  }
}
