
function _buildFlotDataURL(start, end, series) 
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

function _displayFlotChart(elementId, series, start, end, options) {

  var flotOptions = {
    lines: { 
      show: true, 
      lineWidth: 1, 
      fill: 0.5 
    },
    grid: {
       borderWidth: 1,
       hoverable: true
    },
    xaxis: { 
      mode: "time"
    },
    yaxis: {
      min: 0,
      labelWidth: 35
    },
    legend: {
      show: false
    },
    selection: { 
      mode: "x" 
    },
    crosshair: { 
      mode: "x"  
    }
  };
  $.extend(true, flotOptions, options);

  $.ajax({
    url: _buildFlotDataURL(start, end, series),
    type: "GET",
    dataType: "json",
    success: function(data) {
      $.plot(elementId, data, flotOptions);
    }
	});
  
  $('.flot-chart').bind("plotselected", function (event, ranges) {
    _displayFlotChart(elementId, 
                      series, 
                      start, 
                      end, 
                      $.extend(true, {}, options, {
                          xaxis: { 
                            min: ranges.xaxis.from, 
                            max: ranges.xaxis.to 
                          }
                        }));
  });
}

function _flotMegabytesTickFormatter(val, axis) {
  var mb = (val / 1024 / 1024).toFixed();
  if (mb > 1024)
    return (mb / 1024) + "g";
  else
    return mb + "m";
}

function _flotPercentTickFormatter(val, axis) {
  return val + "%";
}

function displayUserMemoryUsageChart(elementId, username, start, end) {
  var series = [["DEF", "Memory", "rsession." + username + ".memory", 
                 "rss", "AVERAGE"]];
  var options = {
    yaxis: {
      tickFormatter: _flotMegabytesTickFormatter
    }
  };
  _displayFlotChart("#" + elementId, series, start, end, options);    
}

function displayUserCpuUtilizationChart(elementId, username, start, end) {
  var series = [["DEF", "CPU", "rsession." + username + ".cpu.usage",
                 "usage", "AVERAGE"]];
  var options = {
    yaxis: {
      min: 0,
      max: 100,
      tickFormatter: _flotPercentTickFormatter
    }
  };
  _displayFlotChart("#" + elementId, series, start, end, options);    
}
