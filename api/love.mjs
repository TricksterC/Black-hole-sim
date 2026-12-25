// Takes a message for the author. They are kept in the database as the list
// "messages", newest first, and nothing on the site can read them.
import { allowed, handler, redis, sender } from './_store.mjs';

const kLongest = 1000, kKept = 20000;

export const POST = handler(async (request) => {
  if (Number(request.headers.get('content-length') ?? 0) > 10000) return [413, { error: 'Too long' }];
  const body = await request.json().catch(() => null);
  const message = typeof body?.message === 'string' ? body.message.trim() : '';
  if (!message || message.length > kLongest) return [400, { error: `Write 1 to ${kLongest} characters` }];
  // People do not see this field, but programs that send spam fill it in.
  if (body.website) return [200, { sent: true }];
  if (!await allowed(`love:${sender(request)}`, 5, 3600) || !await allowed('love', 500, 86400)) {
    return [429, { error: 'Too many messages' }];
  }
  await redis(['LPUSH', 'messages', JSON.stringify({ at: new Date().toISOString(), message })],
    ['LTRIM', 'messages', 0, kKept - 1]);
  return [200, { sent: true }];
});
