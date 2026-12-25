// What the functions here share: the database, and limits on how often they can
// be used. Vercel does not serve files whose names start with an underscore.
import { createHmac } from 'node:crypto';

// Set by the Upstash database once it is connected to the project on Vercel.
const url = () => process.env.KV_REST_API_URL ?? process.env.UPSTASH_REDIS_REST_URL;
const token = () => process.env.KV_REST_API_TOKEN ?? process.env.UPSTASH_REDIS_REST_TOKEN;

// Runs Redis commands, all or none of them, and returns their results.
export async function redis(...commands) {
  const reply = await fetch(`${url()}/multi-exec`, {
    method: 'POST',
    headers: { Authorization: `Bearer ${token()}` },
    body: JSON.stringify(commands),
    signal: AbortSignal.timeout(5000),
  });
  if (!reply.ok) throw new Error(`The database answered ${reply.status}`);
  return (await reply.json()).map(({ result, error }) => {
    if (error) throw new Error(error);
    return result;
  });
}

// Whether this has been done at most `most` times in the last `seconds`.
export async function allowed(what, most, seconds) {
  const [, times] = await redis(['SET', `limit:${what}`, 0, 'EX', seconds, 'NX'], ['INCR', `limit:${what}`]);
  return times <= most;
}

// Tells senders apart without storing their address: the code cannot be turned
// back into one, and is only used in limits, which expire.
export function sender(request) {
  const address = request.headers.get('x-real-ip') ?? 'unknown';
  return createHmac('sha256', token()).update(address).digest('hex').slice(0, 20);
}

const reply = (status, body) => Response.json(body, { status, headers: { 'Cache-Control': 'no-store' } });

// Wraps a function that returns [status, body], for requests from the site itself.
export const handler = (run) => async (request) => {
  if (!url() || !token()) return reply(503, { error: 'No database is connected' });
  if (request.method !== 'GET') {
    const from = request.headers.get('origin');
    if (!from || !URL.canParse(from) || new URL(from).host !== request.headers.get('host')) {
      return reply(403, { error: 'Only for this site' });
    }
  }
  try {
    return reply(...await run(request));
  } catch (error) {
    console.error(error);
    return reply(502, { error: 'The database could not be reached' });
  }
};
