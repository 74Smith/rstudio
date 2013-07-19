
function showProgress(message, subMessage) {
   
   if (subMessage)
     subMessage = '<div style="margin-top: .5em;" class="text-info"><i class="icon-info-sign"></i>&nbsp;' + subMessage + '</div>';      
   else
     subMessage = ''
   progressDiv = $('<div class="modal hide" data-backdrop="static" data-keyboard="false"><div class="modal-header"><h4>' + message + '</h4>' + subMessage + '</div><div class="modal-body"><div class="progress progress-striped active"><div class="bar" style="width: 100%;"></div></div></div></div>');
    
   progressDiv.modal();
  
   return {
      dismiss: function () { 
         $(progressDiv).modal('hide').remove(); 
      }
   };
}

 
function withConfirmation(action, onConfirm) {
   bootbox.animate(false);
   bootbox.confirm("Are you sure you want to " + action,
                   "No", "Yes", onConfirm)
 }
 

function doSessionImpersonate(username, fnCompleted) {
   withConfirmation("login as the user and assume control " +
                     "of their session?", function(ok) {
      if (ok) {
        window.location.href = "../../auth-login-as-user?username=" +
                               encodeURIComponent(username);
      }
   });
}

/*
 * debouncedresize: special jQuery event that happens once after a window resize
 *
 * latest version and complete README available on Github:
 * https://github.com/louisremi/jquery-smartresize
 *
 * Copyright 2012 @louis_remi
 * Licensed under the MIT license.
 *
 * This saved you an hour of work? 
 * Send me music http://www.amazon.co.uk/wishlist/HNTU0468LQON
 */
(function($) {

var $event = $.event,
  $special,
	resizeTimeout;

$special = $event.special.debouncedresize = {
	setup: function() {
		$( this ).on( "resize", $special.handler );
	},
	teardown: function() {
		$( this ).off( "resize", $special.handler );
	},
	handler: function( event, execAsap ) {
		// Save the context
		var context = this,
			args = arguments,
			dispatch = function() {
				// set correct event type
				event.type = "debouncedresize";
				$event.dispatch.apply( context, args );
			};

		if ( resizeTimeout ) {
			clearTimeout( resizeTimeout );
		}

		execAsap ?
			dispatch() :
			resizeTimeout = setTimeout( dispatch, $special.threshold );
	},
	threshold: 150
};

})(jQuery);



