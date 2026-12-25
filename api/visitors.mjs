// The number of visitors. The page sends POST on a browser's first visit, which
// adds one, and GET after that.
import { allowed, handler, redis, sender } from './_store.mjs';

const count = async () => [200, { visitors: Number((await redis(['GET', 'visitors']))[0] ?? 0) }];

export const GET = handler(count);

export const POST = handler(async (request) => {
  // Try-outs of new versions share the database, but are not visits.
  const real = (process.env.VERCEL_ENV ?? 'production') === 'production';
  // Many people can share an address, at a school say, so allow plenty.
  if (!real || !await allowed(`visit:${sender(request)}`, 100, 3600)) return count();
  return [200, { visitors: (await redis(['INCR', 'visitors']))[0] }];
});
