function buildRRDGraphUrl(options, data, lines, areas) {
	var args = {data: [], line: [], area: []}
	var url = "";
	$.extend(args, options);
	
	for (var i = 0; i < data.length; i++) {
  		args.data.push(data[i].join(","))
	}
	for (var i = 0; i < areas.length; i++) {
  		args.area.push(areas[i].join(","))
	}
	for (var i = 0; i < lines.length; i++) {
  		args.lines.push(lines[i].join(","))
	}
	
	url =  'rrd/graph?' + $.param(args);
	return url;
}

function buildRRDDumpUrl(options, data)
{
	var args = {data: [], xport: []}
	var url = "";
	$.extend(args, options);
	
	for (var i = 0; i < data.length; i++) {
  		args.data.push(data[i].join(","))
	}
	for (var i = 0; i < data.length; i++) {
  		args.xport.push(data[i][1] + "," + data[i][1])
	}
	
	url =  'rrd/dump?' + $.param(args);
	return url;
}