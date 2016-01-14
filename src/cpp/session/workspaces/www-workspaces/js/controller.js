
// timestamp to track what version of the model we've seen
var modelTimestamp = 0;

// mutate the model for display in the view
function mutateModel(model) {
   for (var i = 0; i < model.sessions.length; i++) {
      model.sessions[i].idle = model.sessions[i].running && 
                               !model.sessions[i].executing;
   }
   return model;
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


