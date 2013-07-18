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

function buildGraphUrl(options, data)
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
	
	url =  'rrd/rickshaw?' + $.param(args);
	return url;
}

var currentGraph = 'cpu';
var graphPalette = new Rickshaw.Color.Palette();

function renderGraphCPU(start, end, width, height)
{
	var data = [["DEF", "User", "system.cpu", "user", "AVERAGE"],
	  			["DEF", "Nice", "system.cpu", "nice", "AVERAGE"],
	  			["DEF", "System", "system.cpu", "system", "AVERAGE"],
	  			["DEF", "Idle", "system.cpu", "idle", "AVERAGE"]];
  			
	var url = buildGraphUrl({start: start, end: end}, data);
	
	var wrapper = new Rickshaw.Graph.Ajax({
	    element: document.querySelector('#chart'),
	    renderer: 'area',
	    stroke: true,
	    width: width,
	    height: height,
	    interpolation: 'linear',
	    dataURL: url,
		series: [{
					name: 'User',
					color: 'steelblue'
				}, {
					name: 'System',
					color: 'lightsteelblue'
				}, {
					name: 'Idle',
					color: 'lightblue'
				}, {
					name: 'Nice',
					color: '#23415A'
				}],
    	onComplete: function(transport) {
			    var graph = transport.graph;
			    
			    var legend = new Rickshaw.Graph.Legend( {
					element: document.querySelector('#legend'),
					graph: graph
				});
				
				var shelving = new Rickshaw.Graph.Behavior.Series.Toggle({
				    graph: graph,
				    legend: legend
				});
				
				var highlighter = new Rickshaw.Graph.Behavior.Series.Highlight({
				    graph: graph,
				    legend: legend
				});
			    
				var ticksTreatment = 'glow';     
			    
			    var detail = new Rickshaw.Graph.HoverDetail({ 
			    	graph: graph,
			    	yFormatter: function(y) { return Math.floor(y) + " percent"}
			    });
			    
			    var yAxis = new Rickshaw.Graph.Axis.Y({
					graph: graph,
			        orientation: 'left',
					ticksTreatment: ticksTreatment,
					element: document.getElementById('y_axis'),
				});
				yAxis.render();
			    
			    var xAxis = new Rickshaw.Graph.Axis.Time({
					graph: graph,
					ticksTreatment: ticksTreatment
				});
				xAxis.render();
			}
		});
		
	return wrapper
}

function renderGraphMemory(start, end, width, height)
{
	var data = [["DEF", "Available", "system.memory", "available", "AVERAGE"],
	  			["DEF", "Used", "system.memory", "used", "AVERAGE"]];
	  			
	var url = buildGraphUrl({start: start, end: end}, data);

	var wrapper = new Rickshaw.Graph.Ajax({
	    element: document.querySelector('#chart'),
	    renderer: 'area',
	    stroke: true,
	    width: width,
	    height: height,
	    interpolation: 'linear',
	    dataURL: url,
		series: [{
					name: 'Used',
					color: 'steelblue'
				}, {
					name: 'Available',
					color: 'lightsteelblue'
				}],
    	onComplete: function(transport) {
			    var graph = transport.graph;
			    
			    var legend = new Rickshaw.Graph.Legend( {
					element: document.querySelector('#legend'),
					graph: graph
				});
				
				var shelving = new Rickshaw.Graph.Behavior.Series.Toggle({
				    graph: graph,
				    legend: legend
				});
				
				var highlighter = new Rickshaw.Graph.Behavior.Series.Highlight({
				    graph: graph,
				    legend: legend
				});
			    
				var ticksTreatment = 'fancy';     
			    
			    var detail = new Rickshaw.Graph.HoverDetail({ 
			    	graph: graph
			    });
			    
			    var yAxis = new Rickshaw.Graph.Axis.Y({
					graph: graph,
			        orientation: 'left',
					//tickFormat: Rickshaw.Fixtures.Number.formatBase1024KMGTP,
					element: document.getElementById('y_axis'),
				});
				yAxis.render();
			    
			    var xAxis = new Rickshaw.Graph.Axis.Time({
					graph: graph,
					ticksTreatment: ticksTreatment
				});
				xAxis.render();
			}
		});
		
	return wrapper
}

function clearGraph()
{
	$('#chart').html('');
	$('#legend').html('');
	$('#y_axis').html('');
}

function displayGraph(graph, options) 
{	
	var start = "-1day";
	var end = "-1min";
	var width = 500;
	var height = 350;
	if (options['start'])
		start = options['start'];
	
	if (options['end']) 
		end = options['end'];
	
	// reset graph area
	clearGraph();	
	
	// save graph
	currentGraph = graph;

	if (graph == 'cpu') 
	{
		return renderGraphCPU(start, end, width, height);
	}
	if (graph == 'memory') 
	{
		return renderGraphMemory(start, end, width, height);
	}
}
