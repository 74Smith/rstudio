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
	
	url =  'http://localhost:8787/admin/rrd/graph?' + $.param(args);
	console.debug(url);
	return url;
}