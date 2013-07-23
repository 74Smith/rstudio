

var RRDCharts = (function () {

  var RRDCharts = function() {
    
  }
  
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
  
  function _groupStartCookie(group) {
    return group + '-charts-start';
  }
  
  var _colors = {
     yellow: 'rgb(237,194,64)',
     red: 'rgb(203,75,75)',
     green: 'rgb(77,167,77)',
     blue: 'rgb(175,216,248)',
     white: 'rgb(255,255,255)'
  };
  
  
  function _displayFlotChart(elementId, caption, series, start, end, options) {
  
    // get the target element, record it's group, and clear it's childen
    var containerElement = $('#' + elementId);
    containerElement.addClass('chart-container');
    containerElement.empty();
    var group = containerElement.attr('data-group');
    var groupSelector = '.chart-container[data-group="' + group + '"]';
    
    // establish an update chart handler
    containerElement.off('updateChart');
    containerElement.on('updateChart', function(event, uStart, uEnd) {
      var newStart = uStart || start;
      var newEnd = uEnd || end;  
      _displayFlotChart(elementId, caption, series, newStart, newEnd, options);  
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
         aboveData: true,
         backgroundColor: _colors.white
      },
      colors: [_colors.yellow],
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
          var defaultMaxY = flotOptions.yaxis.max;
          if (!defaultMaxY || (maxY > defaultMaxY))
            flotOptions.yaxis.max = maxY;
        }
        $.plot(chartElement, data, flotOptions);
      }
  	});
    
    // trigger an update on selections within this group
    $(chartElement).on('plotselected', function (event, ranges) {
      var uStart = (ranges.xaxis.from / 1000).toFixed();
      var uEnd = (ranges.xaxis.to / 1000).toFixed();
      $(groupSelector).trigger("updateChart", [uStart, uEnd]);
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
    if (start.charAt(0) != '-') {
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
         $.cookie(_groupStartCookie(group), option.value, { expires: 365 });
         $(groupSelector).trigger("updateChart", [option.value, "-1min"]);
      }
  });
  }
  
  function _flotMegabytesTickFormatter(val, axis) {
    var mb = (val / 1000 / 1000).toFixed();
    if (mb >= 1000)
      return (mb/1000).toFixed(1) + "g";
    else
      return mb + "m";
  }
  
  function _flotPercentTickFormatter(val, axis) {
    return val + "%";
  }
  
  function _groupStart(elementId, defaultStart) {
    var group = $('#' + elementId).attr("data-group");
    return $.cookie(_groupStartCookie(group)) || defaultStart;
  }
  
  function _displayMemoryChart(elementId, series, start, options) {
    _displayFlotChart(elementId, 
                      "Memory Usage", 
                      series, 
                      _groupStart(elementId, start), 
                      "-1min", 
                       $.extend(true, {}, options, { 
                        yaxis: {
                          tickFormatter: _flotMegabytesTickFormatter
                        }
                      }));   
  }
  
  function _displayCpuChart(elementId, series, start, options) {
    _displayFlotChart(elementId, 
                      "CPU Utilization", 
                      series, 
                      _groupStart(elementId, start), 
                      "-1min", 
                      $.extend(true, {}, options, { 
                        yaxis: {
                          min: 0,
                          max: 100,
                          tickFormatter: _flotPercentTickFormatter
                        }
                      }));
  }
  
  function displayUserMemoryChart(elementId, username, start) {
    var series = [["DEF", "Memory", "rsession." + username + ".memory", 
                   "rss", "AVERAGE"]];
    _displayMemoryChart(elementId, 
                        series, 
                        start, 
                        {
                          legend: {
                            show: false
                          },
                          yaxis: {
                            autoscaleMargin: 0.3
                          }
                        });    
  }
  
  function displayUserCpuChart(elementId, username, start) {
    var series = [["DEF", "CPU", "rsession." + username + ".cpu.usage",
                   "usage", "AVERAGE"]];
    _displayCpuChart(elementId,
                     series, 
                     start, 
                     {
                        legend: {
                          show: false
                        }
                     });    
  }
  
  function displaySystemMemoryChart(elementId, start) {
     var series = [["DEF", "Used", "system.memory", "used", "AVERAGE"],
                   ["DEF", "Available", "system.memory", "available", "AVERAGE"]];
    _displayMemoryChart(elementId, 
                        series, 
                        start, 
                        {
                           legend: {
                             show: false
                           },
                           yaxis: {
                             autoscaleMax: true
                           },
                           colors: [_colors.yellow,
                                    _colors.white] 
                         });    
  }
  
  function displaySystemCpuChart(elementId, start) {
    var series = [["DEF", "User", "system.cpu", "user", "AVERAGE"],
                  ["DEF", "System", "system.cpu", "system", "AVERAGE"],
  	  			      ["DEF", "Nice", "system.cpu", "nice", "AVERAGE"]];
    _displayCpuChart(elementId, 
                     series, 
                     start, 
                     {
                       colors: [_colors.yellow,
                                _colors.red,
                                _colors.green]
                     });    
  }
  
  function displaySystemLoadChart(elementId, start, cores) {
    var series = [["DEF", "1-Min", "system.load", "1min", "AVERAGE"],
                  ["DEF", "5-Min", "system.load", "5min", "AVERAGE"],
                  ["DEF", "15-Min", "system.load", "15min", "AVERAGE"]];
     _displayFlotChart(elementId, 
                       "Load Average", 
                        series, 
                        _groupStart(elementId, start), 
                        "-1min", 
                        {
                          series: {
                            stack: false,
                            lines: { 
                              lineWidth: 1, 
                              fill: 0.0 
                            }
                          },
                          shadowSize: 0,
                          legend: {
                            show: true
                          },
                          yaxis: {
                            min: 0,
                            max: (cores > 0) ? cores : null,
                            autoscaleMax: true
                          },
                          colors: [_colors.yellow,
                                   _colors.red,
                                   _colors.green]
                        });
  }
  
  function displayRSessionsChart(elementId, start) {
    var series = [["DEF", "Count", "rsessions.count", "count", "AVERAGE"]];
     _displayFlotChart(elementId, 
                       "Active Sessions", 
                        series, 
                        _groupStart(elementId, start), 
                        "-1min", 
                        {
                          series: {
                            lines: { 
                              lineWidth: 1, 
                              fill: 0.0 
                            }
                          },
                          legend: {
                            show: false
                          },
                          yaxis: {
                            min: 0,
                            minTickSize: 1,
                            tickDecimals: 0,
                            autoscaleMargin: 0.3
                          }
                        });
  }
  
  RRDCharts.prototype = {
    constructor: RRDCharts,
    displayUserMemoryChart: displayUserMemoryChart,
    displayUserCpuChart: displayUserCpuChart,
    displaySystemMemoryChart: displaySystemMemoryChart,
    displaySystemCpuChart: displaySystemCpuChart,
    displaySystemLoadChart: displaySystemLoadChart,
    displayRSessionsChart: displayRSessionsChart
  }

  return RRDCharts;

})();


$(document).ready(function () {
  
  $(window).on("debouncedresize", function( event ) {
    $('.chart-container').trigger("updateChart");
  });
   
});
        



