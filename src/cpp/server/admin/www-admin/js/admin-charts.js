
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

  function addUserSessionsChart(elementId, username, options) {
     var series = [["DEF", "Count", "rsession." + username + ".sessions.count", "count", "AVERAGE"]];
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
  
  RStudioAdminCharts.prototype = new RRDCharts();
  RStudioAdminCharts.prototype.constructor = RStudioAdminCharts;
  RStudioAdminCharts.prototype.addRSessionsChart = addRSessionsChart;
  RStudioAdminCharts.prototype.addUserCpuChart = addUserCpuChart;
  RStudioAdminCharts.prototype.addUserMemoryChart = addUserMemoryChart;
  RStudioAdminCharts.prototype.addUserSessionsChart = addUserSessionsChart;
  return RStudioAdminCharts;   
})();


