import Project from '../Project';
import ProjectTutorial from '../ProjectTutorial';
import React from 'react';
import { IModel, IRecentProject } from '../client/Interface';
import { navigate } from '../client/Navigation';

export interface HomepageProjectsProps {
  model: IModel
  enabled: boolean
  onNavigateProject: (project: IRecentProject) => void
}

export function HomepageProjects(props: HomepageProjectsProps): JSX.Element {
  const { model, enabled, onNavigateProject } = props;

  const projects = model.projects.map((p: IRecentProject): JSX.Element => {
    const navigateProject = () => onNavigateProject(p);
    return <Project project={ p } key={ p.id } onNavigate={ navigateProject } />;
  });

  const newProjectLambda = () => { navigate(model.new_project_url); };
  const openProjectLambda = () => { navigate(model.open_project_url); };

  if (projects.length < 1) {
    if (!model.launcher_sessions) {
      projects.push(
        <div key="new-project-li" role="listitem">
          <a key="new-project" href="#" onClick={ newProjectLambda }>
            <ProjectTutorial />
          </a>
        </div>
      );
    } else {
      projects.push(
        <div key="no-projects" className="visuallyHidden" role="listitem">No projects</div>
      );
    }
  }

  return (
    <div id="projectsList" className="section extraMarginBottom ">
      <div className="sectionTitle flex">
        <div id="projectsListTitle" role="heading" aria-level={ 2 }>
          Projects
        </div>
        { !model.launcher_sessions && enabled ? (
          <div className="actionBar inline showTitles">
            <button id="newProjectBtn" className="action newProject emphasize" type="button"
              onClick={ newProjectLambda }>
              New Project
            </button>
            <button id="openProjectBtn" className="action openProject" type="button"
              onClick={ openProjectLambda }>
                Open Project
            </button>
          </div>
        ) : null }
      </div>
      <div role="list" aria-labelledby="projectsListTitle">
        { projects }
      </div>
    </div>
  );
}
