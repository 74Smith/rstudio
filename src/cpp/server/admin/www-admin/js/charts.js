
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
  
  // create a new update chart handler
  containerElement.off('updateChart');
  containerElement.on('updateChart', function(event, uStart, uOptions) {
    var newStart = uStart || start;
    var newOptions = uOptions || options;
    _displayFlotChart(elementId, caption, series, newStart, end, newOptions);  
  });
  
  // create the header
  var headerElement = $("<div class='row-fluid'></div>");
  
  // append the caption to the header
  $(headerElement).append("<span class='chart-caption pull-left'>" + 
                          caption + "</span>");
  
  // append the time selector to the header
  var rangeForm = $('<form class="form-inline chart-range-form pull-left">' +
                    '<select class="chart-range">' +
                      '<option value="-1day">1 day</option>' +
                      '<option value="-1week">1 week</option>' +
                      '<option value="-1month">1 month</option>' +
                      '<option value="-1year">1 year</option>' +
                    '</select>' +
                   '</form>');                   
  $(headerElement).append(rangeForm);
  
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
  
  // establish default options then allow overrides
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

  // render the chart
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
  
  // trigger an update on selections
  $(chartElement).on('plotselected', function (event, ranges) {
    $('.chart-container').trigger("updateChart", 
         [start,
          $.extend(true, {}, options, {
                                xaxis: { 
                                  min: ranges.xaxis.from, 
                                  max: ranges.xaxis.to,
                                  zoomed: true
                                }
                              })]); 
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
  
  // manage range selector
  var rangeSelect = $(rangeForm).find(".chart-range").get(0);
  var rangeOptions = rangeSelect.options;
  for (var i=0; i<rangeOptions.length; i++) {
    if (rangeOptions[i].value === start) {
      rangeSelect.selectedIndex = i;
      break;
    }
  }
  // add zoomed if appropriate
  var zoomed = "(Zoomed)";
  if (options.xaxis && options.xaxis.zoomed) {
     var index = rangeOptions.length;
     var zoomedOption = $('<option>' + zoomed + '</option>').get(0);
     rangeOptions[index] = zoomedOption;
     rangeSelect.selectedIndex = index;
  }  
  
  // subscribe to selection changed events
  $(rangeSelect).on('change', function(event) {
    var select = event.target;
    var option = select.options[select.selectedIndex];
    if (option.value != zoomed) {
       $('.chart-container').trigger("updateChart", 
         [option.value,
          $.extend(true, {}, options, {
                                xaxis: { 
                                  min: null, 
                                  max: null,
                                  zoomed: false
                                }
                              })]); 
    }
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
    $('.chart-container').trigger("updateChart");
  });
  
  displayFunction();
}




