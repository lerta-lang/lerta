// Serves the requests of load.lerta at a free port of 127.0.0.1, which it prints first, in as many
// worker processes as its argument says, which the cluster's primary hands connections.
const cluster = require('cluster');
const http = require('http');

const handle = (request, response) => {
  switch (request.url) {
    case '/hello':
      response.end('Hello, world!');
      break;
    case '/json':
      response.end(JSON.stringify({ id: 1, name: 'lerta', tags: ['fast', 'small'] }));
      break;
    case '/echo': {
      const chunks = [];
      request.on('data', (chunk) => chunks.push(chunk));
      request.on('end', () => response.end(Buffer.concat(chunks)));
      break;
    }
    default:
      response.statusCode = 404;
      response.end();
  }
};

if (cluster.isPrimary) {
  const workers = Number(process.argv[2] ?? 1);
  if (!(Number.isInteger(workers) && workers >= 1)) {
    throw new Error(`not a count of workers: ${process.argv[2]}`);
  }
  let listening = 0;
  for (let i = 0; i < workers; i++) {
    cluster.fork().on('listening', ({ port }) => {
      if (++listening === workers) console.log(port);
    });
  }
} else {
  // Port 0 gives the workers one port, which the primary listens at for them.
  http.createServer(handle).listen(0, '127.0.0.1');
}
