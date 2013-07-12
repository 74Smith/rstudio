$(document).ready(function () 
{
   // make default nav item active
	$('#stats-nav li a:first').parent().addClass('active');	

   // make nav item active when click
   $('#stats-nav li a').click(function (e)
   {
      $('#stats-nav li.active').removeClass('active')
      $(this).parent('li').addClass('active')
   });

   // display graph
   displayGraph(currentGraph, {});
});
