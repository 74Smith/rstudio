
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

