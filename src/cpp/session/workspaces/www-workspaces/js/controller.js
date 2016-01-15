
// timestamp to track what version of the model we've seen
var modelTimestamp = 0;

// formats time (in ms since epoch) to a friendly string
function formatTime(ms, inSeconds) {
   // convert fractional seconds to ms
   var now = new Date();
   var then = new Date(inSeconds ? ms * 1000 : ms);
   if (then.toLocaleDateString() === now.toLocaleDateString())
      return "Today, " + then.toLocaleTimeString();
   else
      return then.toLocaleDateString();
}

// formats a group of times
function formatTimes(model, key, timeKey, inSeconds, formattedKey) {
   for (var i = 0; i < model[key].length; i++) {
      if (model[key][i][timeKey]) {
         model[key][i][formattedKey] = formatTime(
               model[key][i][timeKey], inSeconds);
      }
   }
}

// mutate the model for display in the view
function mutateModel(model) {

   // align with session status description in RStudio proper
   for (var i = 0; i < model.sessions.length; i++) {
      model.sessions[i].idle = model.sessions[i].running && 
                               !model.sessions[i].executing;
      if (model.sessions[i].display_name === "~") {
         model.sessions[i].display_name = "(Home)";
      }
   }

   // merge shared projects with MRU projects
   for (i = 0; i < model.shared_projects.length; i++) {
      var project = model.shared_projects[i];

      // see if the project already exists--if it does, don't overwrite it, but
      // mark it as shared
      var inMru = false;
      for (var j = 0; j < model.projects.length; j++) {
         if (model.projects[j].id === project.project_id) {
            model.projects[j].is_shared = true;
            inMru = true;
            break;
         }
      }
      if (inMru)
         continue;

      // extract project name from directory
      var projectName = project.project_dir.substring(
            project.project_dir.lastIndexOf("/") + 1);
      
      // ascertain the "last use" time for this project (for shared projects
      // this is the time the project was shared with us)
      var lastUsed = project.shared_at; 
      if (project.share_times) {
         for (j = 0; j < project.share_times.length; j++) {
            if (project.share_times[j].user === model.username) {
               lastUsed = project.share_times[j].time;
               break;
            }
         }
      }

      // add to the projects list
      model.projects.push({
         id:        project.project_id,
         last_used: lastUsed,
         name:      projectName,
         owner:     project.project_owner,
         path:      project.project_dir, 
         url:       project.url,
         is_shared: true
      });
   }

   // sort the projects list for recency
   model.projects.sort(function(p1, p2) {
      return p2.last_used - p1.last_used;
   });

   // format recent dates
   formatTimes(model, "projects", "last_used", false, "last_used_formatted");
   formatTimes(model, "recently_published", "when", true, "when_formatted");

   // sort published content into apps and reports
   model.published_apps = [];
   model.published_reports = [];
   for (i = 0; i < model.recently_published.length; i++) {
      var published = model.recently_published[i];

      // heuristic for distinguishing apps from reports
      var ext = published.appPath.substring(
            published.appPath.lastIndexOf(".") + 1);
      if (ext === "R" || ext === "r" || ext.length > 4) {
         // single-file Shiny apps or directories
         model.published_apps.push(published);
      } else {
         // other file extensions
         model.published_reports.push(published);
      }
   }
   
   // mark presence/absence
   model.has_sessions  = model.sessions.length > 0;
   model.has_projects  = model.projects.length > 0;
   model.has_apps      = model.published_apps.length > 0;
   model.has_reports   = model.published_reports.length > 0;
   model.has_published = model.has_apps || model.has_reports;
  
   return model;
}

function initBehavior() {
   function setSessionHighlight(href, highlight) {
      // strip querystring from URL
      var idx = href.lastIndexOf("?");
      if (idx > 0)
         href = href.substr(0, idx);
        
      // highlight matching elements
      var matching = $("div[data-project-url='" + href + "']");
      if (highlight)
         matching.addClass("hijack");
      else
         matching.removeClass("hijack");
   }

   $(".project-link").mouseover(function(evt) {
      setSessionHighlight(evt.target.href, true);
   });

   $(".project-link").mouseout(function(evt) {
      setSessionHighlight(evt.target.href, false);
   });
}

// update the model 
function updateModel() {
   
   $.ajax("model?timestamp=" + modelTimestamp, {
      
      success: function(model) {
           
         // update timestamp
         modelTimestamp = model.timestamp;
           
         // update view
         var template = $('#viewTemplate').html();
         var html = Mustache.to_html(template, mutateModel(model));
         $('#view').html(html);

         // initialize behaviors on new elements
         initBehavior();
           
         // long poll for the model again
         updateModel();
      },
        
      error: function() {
         console.log("API error occurred!");
      }
   });
}


// initialize by updating the model (updateModel will call 
// itself back to long poll for model changes)
$(document).ready(function(){
   updateModel();
});


