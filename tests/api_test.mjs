// Checks the functions behind the visitor count and the messages.
import assert from 'node:assert/strict';
import { beforeEach, test } from 'node:test';

import * as love from '../api/love.mjs';
import * as visitors from '../api/visitors.mjs';
import { fakeRedis } from './fake_redis.mjs';

let data;
beforeEach(() => { data = fakeRedis(); delete process.env.VERCEL_ENV; });

const send = (body, { origin = 'https://hole.test', ip = '1.2.3.4' } = {}) => new Request('https://hole.test/api', {
  method: 'POST', body: JSON.stringify(body), headers: { host: 'hole.test', 'x-real-ip': ip, ...(origin && { origin }) },
});
const messages = () => (data.get('messages') ?? []).map((m) => JSON.parse(m).message);

test('visitors are counted, and looking does not count', async () => {
  const look = async () => (await (await visitors.GET(new Request('https://hole.test/api'))).json()).visitors;
  assert.equal(await look(), 0);
  assert.deepEqual(await (await visitors.POST(send({}))).json(), { visitors: 1 });
  assert.deepEqual(await (await visitors.POST(send({}))).json(), { visitors: 2 });
  assert.equal(await look(), 2);
});

test('one address cannot run up the count', async () => {
  for (let i = 0; i < 150; ++i) await visitors.POST(send({}));
  assert.equal(data.get('visitors'), '100');
  await visitors.POST(send({}, { ip: '5.6.7.8' }));
  assert.equal(data.get('visitors'), '101');
});

test('previews of new versions are not visits', async () => {
  process.env.VERCEL_ENV = 'preview';
  assert.deepEqual(await (await visitors.POST(send({}))).json(), { visitors: 0 });
});

test('messages are kept, newest first', async () => {
  assert.equal((await love.POST(send({ message: '  Loved it ' }))).status, 200);
  assert.equal((await love.POST(send({ message: 'More ❤️ <b>holes</b>' }))).status, 200);
  assert.deepEqual(messages(), ['More ❤️ <b>holes</b>', 'Loved it']);
});

test('bad messages are turned down', async () => {
  for (const body of [{}, null, { message: '   ' }, { message: 5 }, { message: 'x'.repeat(1001) }]) {
    assert.equal((await love.POST(send(body))).status, 400);
  }
  assert.equal((await love.POST(send({ message: 'x'.repeat(1000) }))).status, 200);
  assert.equal((await love.POST(send({ message: 'Buy', website: 'spam.test' }))).status, 200);
  assert.equal(messages().length, 1);
});

test('one address can send five messages an hour', async () => {
  const sent = [];
  for (let i = 0; i < 7; ++i) sent.push((await love.POST(send({ message: `${i}` }))).status);
  assert.deepEqual(sent, [200, 200, 200, 200, 200, 429, 429]);
  assert.equal((await love.POST(send({ message: 'hi' }, { ip: '5.6.7.8' }))).status, 200);
});

test('no address is stored', async () => {
  await visitors.POST(send({}));
  await love.POST(send({ message: 'hi' }));
  assert.ok(!JSON.stringify([...data]).includes('1.2.3.4'));
});

test('other sites are refused', async () => {
  for (const origin of ['https://else.test', 'null', '']) {
    assert.equal((await love.POST(send({ message: 'hi' }, { origin }))).status, 403);
    assert.equal((await visitors.POST(send({}, { origin }))).status, 403);
  }
});

test('without a database, or with a broken one, it says so', async (t) => {
  t.mock.method(console, 'error', () => {});
  process.env.KV_REST_API_TOKEN = 'wrong';
  assert.equal((await love.POST(send({ message: 'hi' }))).status, 502);
  delete process.env.KV_REST_API_TOKEN;
  assert.equal((await visitors.GET(new Request('https://hole.test/api'))).status, 503);
});
