
function buildFlotDataURL(start, end, series) 
{
  var args = {start: start, end: end, data: [], xport: []}
	
  var url = "";
  for (var i = 0; i < series.length; i++) {
  		args.data.push(series[i].join(","))
	}
	for (var i = 0; i < series.length; i++) {
  		args.xport.push(series[i][1] + "," + series[i][1])
	}
	
	url =  'rrd/flot?' + $.param(args);
	return url;
}

function displayFlotChart(elementId, series, start, end, options) {

  var flotOptions = {
    lines: { 
      show: true, 
      lineWidth: 1, 
      fill: 0.5 
    },
    xaxis: { 
      mode: "time"
    }
  };
  $.extend(true, flotOptions, options);

  $.ajax({
    url: buildFlotDataURL(start, end, series),
    type: "GET",
    dataType: "json",
    success: function(data) {
      $.plot(elementId, data, flotOptions);
    }
	});
}

