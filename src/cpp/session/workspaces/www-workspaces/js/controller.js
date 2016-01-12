

// timestamp to track what version of the model we've seen
var modelTimestamp = 0;

// update the model 
function updateModel() {
   
   $.ajax("model?timestamp=" + modelTimestamp, {
      
      success: function(model) {
           
         // update timestamp
         modelTimestamp = model.timestamp;
           
         // update view
         updateView(model);
           
         // long poll for the model again
         updateModel();
      },
        
      error: function() {
         console.log("API error occurred!");
      }
      
   });
}

// update the view
function updateView(model) {
   
   // render a mustache template
   function renderTemplate(name) {
      var template = $('#' + name + ' script:first-of-type').html();
      var html = Mustache.to_html(template, model);
      $('#' + name).html(html);
   }
   
   // render templates
   renderTemplate('sessions');
}


// initialize by updating the model (updateModel will call 
// itself back to long poll for model changes)
$(document).ready(function(){
   updateModel();
});


