// Stands in for the database: answers the few commands that api/ sends.
export function fakeRedis() {
  const data = new Map();
  const run = ([command, key, ...rest]) => {
    switch (command) {
      case 'GET': return data.get(key) ?? null;
      case 'SET':
        if (rest.includes('NX') && data.has(key)) return null;
        data.set(key, String(rest[0]));
        return 'OK';
      case 'INCR': data.set(key, String(Number(data.get(key) ?? 0) + 1)); return Number(data.get(key));
      case 'LPUSH': data.set(key, [rest[0], ...(data.get(key) ?? [])]); return data.get(key).length;
      case 'LTRIM': data.set(key, data.get(key).slice(rest[0], rest[1] + 1)); return 'OK';
      default: throw new Error(`Unexpected command ${command}`);
    }
  };
  process.env.KV_REST_API_URL = 'https://database.test';
  process.env.KV_REST_API_TOKEN = 'secret';
  globalThis.fetch = async (url, { headers, body }) => {
    if (url !== 'https://database.test/multi-exec' || headers.Authorization !== 'Bearer secret') {
      return new Response('', { status: 401 });
    }
    return Response.json(JSON.parse(body).map((command) => ({ result: run(command) })));
  };
  return data;
}
