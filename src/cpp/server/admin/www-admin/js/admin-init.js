
$(document).ready(function () {

  // manage active page
  $('a[href="' + this.location.pathname.split('/').pop() + '"]')
                                           .parent().addClass('active');

  // add alert-info style to datatables processing
  $('.dataTables_processing')
      .prepend('<i class="icon-spinner icon-spin"></i>&nbsp;');

});
