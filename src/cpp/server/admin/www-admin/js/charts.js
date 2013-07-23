

var RRDCharts = (function () {

  var RRDCharts = function(serverUrl, group, defaultStart) {
    _serverUrl = serverUrl;
    _group = group;
    _defaultStart = defaultStart;
    
    // resize with window (requires jquery.smartreisze plugin)    
    $(window).on("debouncedresize", function( event ) {
      $(_groupSelector()).trigger("updateChart");
    });
  }
  
  function addChart(elementId, caption, series, options) {
    _addChart(elementId, caption, series, options);
  }
  
  function addScopedMemoryChart(elementId, scope, options) {
    var series = [["DEF", "Memory", scope + ".memory", 
                   "rss", "AVERAGE"]];
    _addMemoryChart(elementId, 
                    series, 
                    $.extend(true, {}, {
                      legend: {
                        show: false
                      },
                      yaxis: {
                        autoscaleMargin: 0.3
                      }
                    }, options));    
  }
  
  function addScopedCpuChart(elementId, scope, options) {
    var series = [["DEF", "CPU", scope + ".cpu.usage",
                   "usage", "AVERAGE"]];
    _addCpuChart(elementId,
                 series, 
                 $.extend(true, {}, {
                    legend: {
                      show: false
                    }
                 }, options));    
  }
  
  function addSystemMemoryChart(elementId, options) {
     var series = [["DEF", "Used", "system.memory", "used", "AVERAGE"],
                   ["DEF", "Available", "system.memory", "available", "AVERAGE"]];
    _addMemoryChart(elementId, 
                    series, 
                    $.extend(true, {}, {
                       legend: {
                         show: false
                       },
                       yaxis: {
                         autoscaleMax: true
                       },
                       colors: [_colors.yellow,
                                _colors.white] 
                     }, options));    
  }
  
  function addSystemCpuChart(elementId, options) {
    var series = [["DEF", "User", "system.cpu", "user", "AVERAGE"],
                  ["DEF", "System", "system.cpu", "system", "AVERAGE"],
  	  			      ["DEF", "Nice", "system.cpu", "nice", "AVERAGE"]];
    _addCpuChart(elementId, 
                 series, 
                 $.extend(true, {}, {
                   colors: [_colors.yellow,
                            _colors.red,
                            _colors.green]
                 }, options));    
  }
  
  function addSystemLoadChart(elementId, cores, options) {
    var series = [["DEF", "1-Min", "system.load", "1min", "AVERAGE"],
                  ["DEF", "5-Min", "system.load", "5min", "AVERAGE"],
                  ["DEF", "15-Min", "system.load", "15min", "AVERAGE"]];
     addChart(elementId, 
              "Load Average", 
              series, 
              $.extend(true, {}, {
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
              }, options));
  }
  
  function _buildFlotDataURL(start, end, series) {
    var args = {start: start, end: end, data: [], xport: []}
    
    var url = "";
    for (var i = 0; i < series.length; i++) {
    		args.data.push(series[i].join(","))
  	}
  	for (var i = 0; i < series.length; i++) {
    		args.xport.push(series[i][1] + "," + series[i][1])
  	}
  	
  	url =  _serverUrl + '?' + $.param(args);
  	return url;
  }
  
  function _groupStartCookie() {
    return _group + '-charts-start';
  }
  
  function _groupSelector() {
    return '.chart-container[data-group="' + _group + '"]';
  }
  
  function _mbTickFormatter(val, axis) {
    var mb = (val / 1000 / 1000).toFixed();
    if (mb >= 1000)
      return (mb/1000).toFixed(1) + "g";
    else
      return mb + "m";
  }
  
  function _percentTickFormatter(val, axis) {
    return val + "%";
  }
  
  function _addMemoryChart(elementId, series, options) {
    addChart(elementId, 
             "Memory Usage", 
              series, 
              $.extend(true, {}, options, { 
                yaxis: {
                tickFormatter: _mbTickFormatter
              }
            }));   
  }
  
  function _addCpuChart(elementId, series, options) {
    addChart(elementId, 
             "CPU Utilization", 
             series, 
             $.extend(true, {}, options, { 
                yaxis: {
                  min: 0,
                  max: 100,
                  tickFormatter: _percentTickFormatter
                }
             }));
  }
  
  function _addChart(elementId, caption, series, options, start, end) {
  
    // defaults for options, start, and end
    options = options || {};
    start = start || $.cookie(_groupStartCookie()) || _defaultStart;
    end = end || "-1min";
  
    // get the target element, add the group, and clear it's childen
    var containerElement = $('#' + elementId);
    containerElement.addClass('chart-container');
    containerElement.attr("data-group", _group)
    containerElement.empty();
    
    // establish an update chart handler
    containerElement.off('updateChart');
    containerElement.on('updateChart', function(event, uStart, uEnd) {
      var newStart = uStart || start;
      var newEnd = uEnd || end;  
      _addChart(elementId, caption, series, options, newStart, newEnd);  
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
      $(_groupSelector()).trigger("updateChart", [uStart, uEnd]);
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
         $.cookie(_groupStartCookie(), option.value, { expires: 365 });
         $(_groupSelector()).trigger("updateChart", [option.value, "-1min"]);
      }
    });
  }
  
  
  var _serverUrl = null;
  var _group = null;
  var _defaultStart = null;
  
  var _colors = {
     yellow: 'rgb(237,194,64)',
     red: 'rgb(203,75,75)',
     green: 'rgb(77,167,77)',
     blue: 'rgb(175,216,248)',
     white: 'rgb(255,255,255)'
  };
  
  RRDCharts.prototype = {
    constructor: RRDCharts,
    addChart: addChart,
    addScopedMemoryChart: addScopedMemoryChart,
    addScopedCpuChart: addScopedCpuChart,
    addSystemMemoryChart: addSystemMemoryChart,
    addSystemCpuChart: addSystemCpuChart,
    addSystemLoadChart: addSystemLoadChart
  }

  return RRDCharts;

})();


var RStudioAdminCharts = (function () {
          
  var RStudioAdminCharts = function(group, defaultStart) {
    RRDCharts.call(this, "rrd/flot", group, defaultStart);
  } 
  
  function addUserCpuChart(elementId, username, options) {
    RRDCharts.prototype.addScopedCpuChart.call(this,
                                               elementId,
                                               "rsession." + username,
                                               options);
  }
 
  function addUserMemoryChart(elementId, username, options) {
    RRDCharts.prototype.addScopedMemoryChart.call(this,
                                                  elementId,
                                                 "rsession." + username,
                                                  options);
  }
 
  function addRSessionsChart(elementId, options) {
    var series = [["DEF", "Count", "rsessions.count", "count", "AVERAGE"]];
     RRDCharts.prototype.addChart.call(this, elementId, 
              "Active Sessions", 
              series, 
              $.extend(true, {}, {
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
              }, options));
  }
  
  
  $.extend(RStudioAdminCharts.prototype, RRDCharts.prototype, {
      constructor: RStudioAdminCharts,
      addRSessionsChart: addRSessionsChart,
      addUserCpuChart: addUserCpuChart,
      addUserMemoryChart: addUserMemoryChart
  });

  return RStudioAdminCharts;   
})();


