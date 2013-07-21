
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

function _displayFlotChart(elementId, caption, series, start, end, options) {

  // get the target element and clear it's childen
  var containerElement = $('#' + elementId);
  containerElement.addClass('chart-container');
  containerElement.empty();
  
  // create the header
  var headerElement = $("<div class='row-fluid'></div>");
  
  // append the caption to the header
  $(headerElement).append("<span class='chart-caption pull-left'>" + 
                          caption + "</span>");
  
  // append the time selector to the header
  var rangeSelect = $('<select class="chart-range pull-left">' +
                        '<option>1 day</option>' +
                        '<option>1 week</option>' +
                        '<option>1 month</option>' +
                        '<option>1 year</option>' +
                        '<option>(Zoomed)</option>' +
                     '</select>');
  $(headerElement).append(rangeSelect);
  
  // append the x-axis display to the header
  var timeLabel = $("<span class='chart-time text-info pull-left'></span>");
  $(headerElement).append(timeLabel);
  
   // append the legend to the header
  var legendElement = $("<span class='chart-legend pull-right'></span");
  $(headerElement).append(legendElement);
   
  // now add the header
  $(containerElement).append(headerElement);
  
  // create the chart element and append it to the container
  var chartElement = $("<div class='chart-graphic'></div>");
  $(containerElement).append(chartElement);
  
  var flotOptions = {
    series: {
      stack: true,
      lines: { 
        show: true, 
        lineWidth: 0, 
        fill: 0.5 
      }
    },
    grid: {
       borderWidth: 1,
       hoverable: true,
       autoHighlight: false,
    },
    legend: {
       container: legendElement,
       noColumns: series.length
    },
    xaxis: { 
      mode: "time",
      timezone: "browser"
    },
    yaxis: {
      labelWidth: 35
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
      
      // see if we should scale the y axis to it's max (good for stats that
      // cumulate to 100% of system resources i.e. memory used/available)
      if (flotOptions.yaxis.autoscaleMax) {
        var maxY = 0;
        for (var i=0; i<data[0].data.length; i++) {
          var totalY = 0;
          for (var s=0; s<data.length; s++)
            totalY += data[s].data[i][1];
          if (totalY > maxY)
            maxY = totalY;
        }
        flotOptions.yaxis.max = maxY;
      }
       
      $.plot(chartElement, data, flotOptions);
    }
	});
  
  // bind to the selection event of all plots on the page (they all
  // upate their range together)
  $('.chart-graphic').bind("plotselected", function (event, ranges) {
    _displayFlotChart(elementId, 
                      caption,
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
  
  // bind to plothover to track time
  $(chartElement).bind("plothover", function (event, pos, item) {
      var date = new Date(pos.x);
      $(timeLabel).text(date.toLocaleDateString() + ' ' +
                        date.toLocaleTimeString());
      
  });
  
  $(chartElement).mouseleave(function(ev) {
      $(timeLabel).text('');
  });
}

function _flotMegabytesTickFormatter(val, axis) {
  var mb = (val / 1024 / 1024).toFixed();
  return mb + "m";
}

function _flotPercentTickFormatter(val, axis) {
  return val + "%";
}

var _colors = {
   yellow: 'rgb(237,194,64)',
   red: 'rgb(203,75,75)',
   green: 'rgb(77,167,77)',
   blue: 'rgb(175,216,248)'
};

function _displayMemoryUsageChart(elementId, series, start, end, options) {
  _displayFlotChart(elementId, 
                    "Memory Usage", 
                    series, 
                    start, 
                    end, 
                     $.extend(true, {}, options, { 
                      yaxis: {
                        tickFormatter: _flotMegabytesTickFormatter
                      }
                    }));   
}

function _displayCpuUtilizationChart(elementId, series, start, end, options) {
  _displayFlotChart(elementId, 
                    "CPU Percentage", 
                    series, 
                    start, 
                    end, 
                    $.extend(true, {}, options, { 
                      yaxis: {
                        min: 0,
                        max: 100,
                        tickFormatter: _flotPercentTickFormatter
                      }
                    }));
}

function displayUserMemoryUsageChart(elementId, username, start, end) {
  var series = [["DEF", "Memory", "rsession." + username + ".memory", 
                 "rss", "AVERAGE"]];
  _displayMemoryUsageChart(elementId, 
                           series, 
                           start, 
                           end,
                           {
                              legend: {
                                show: false
                              },
                              colors: [_colors.yellow]
                           });    
}

function displayUserCpuUtilizationChart(elementId, username, start, end) {
  var series = [["DEF", "CPU", "rsession." + username + ".cpu.usage",
                 "usage", "AVERAGE"]];
  _displayCpuUtilizationChart(elementId, 
                              series, 
                              start, 
                              end,
                              {
                                legend: {
                                  show: false
                                },
                                colors: [_colors.yellow]
                              });    
}

function displaySystemMemoryUsageChart(elementId, start, end) {
   var series = [["DEF", "Used", "system.memory", "used", "AVERAGE"],
                 ["DEF", "Available", "system.memory", "available", "AVERAGE"]];
  _displayMemoryUsageChart(elementId, 
                           series, 
                           start, 
                           end, 
                           {
                              yaxis: {
                                autoscaleMax: true
                              },
                              colors: [_colors.yellow,
                                       _colors.blue]
                                       
                           });    
}

function displaySystemCpuUtilizationChart(elementId, start, end) {
  var series = [["DEF", "User", "system.cpu", "user", "AVERAGE"],
                ["DEF", "System", "system.cpu", "system", "AVERAGE"],
	  			      ["DEF", "Nice", "system.cpu", "nice", "AVERAGE"],
                ["DEF", "Idle", "system.cpu", "idle", "AVERAGE"]];
  _displayCpuUtilizationChart(elementId, 
                              series, 
                              start, 
                              end,
                              {
                                colors: [_colors.yellow,
                                         _colors.red,
                                         _colors.green,
                                         _colors.blue]
                              });    
}

function displayCharts(displayFunction) {
   
  $(window).on("debouncedresize", function( event ) {
    displayFunction();
  });
  
  displayFunction();
}




