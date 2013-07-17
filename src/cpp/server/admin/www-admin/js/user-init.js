
$(document).ready(function () {

  // manage active page
  var location = window.location;
  $('a[href="' + location.pathname.split('/').pop() 
               + location.search + '"]')
        .parent().addClass('active');
});