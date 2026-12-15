import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, statSync } from 'node:fs';
import compile from '../api/compile.js';
import health from '../api/health.js';
import example from '../api/example.js';

function request(method='GET', query={}, body='', headers={}) {
  return { method, query, body, headers };
}
async function invoke(handler, req) {
  const res = {
    statusCode: 200, headers: {}, content: undefined,
    setHeader(k,v) {this.headers[k]=v; return this;},
    status(n) {this.statusCode=n;return this;},
    json(value) {this.content=value;return this;},
    send(value) {this.content=value;return this;}
  };
  await handler(req,res);
  return res;
}
const sample=readFileSync('examples/B1_precedence.cm','utf8');
for (const stage of ['check','tokens','ast','symbols','ir','llvm']) {
  test(`real C compiler: ${stage}`,async()=>{
    const r=await invoke(compile,request('POST',{stage},sample,{'content-type':'text/plain'}));
    assert.equal(r.statusCode,200);
    assert.equal(r.content.ok,true,JSON.stringify(r.content));
    assert.equal(r.content.exit_code,0);
    assert.ok(r.content.output.length>10);
  });
}
test('invalid program surfaces real compiler error',async()=>{
  const r=await invoke(compile,request('POST',{stage:'check'},'int main(void) { int a = ; return 0; }',{'content-type':'text/plain'}));
  assert.equal(r.statusCode,200);
  assert.equal(r.content.ok,false);
  assert.ok(/ERROR|error/i.test(r.content.output));
});
test('assembly blocked with useful message on hosted environment',async()=>{
  const r=await invoke(compile,request('POST',{stage:'assembly'},sample,{'content-type':'text/plain'}));
  assert.equal(r.statusCode,422);
  assert.match(r.content.error,/llc/);
});
test('unknown stage rejected',async()=>{
  const r=await invoke(compile,request('POST',{stage:'--help'},sample,{'content-type':'text/plain'}));
  assert.equal(r.statusCode,400);
});
test('request source size limited',async()=>{
  const r=await invoke(compile,request('POST',{stage:'check'},'a'.repeat(128*1024+1),{'content-type':'text/plain'}));
  assert.equal(r.statusCode,413);
});
test('health sees compiled native C binary',async()=>{
  assert.ok(statSync('bin/cminorcc').size>1000);
  const r=await invoke(health,request());
  assert.equal(r.statusCode,200);
  assert.equal(r.content.compiler_available,true);
});
test('example loaded from original source file',async()=>{
  const r=await invoke(example,request('GET',{name:'B3_loops.cm'}));
  assert.equal(r.statusCode,200);
  assert.match(r.content,/for \(/);
});
test('examples path traversal denied',async()=>{
  const r=await invoke(example,request('GET',{name:'../package.json'}));
  assert.equal(r.statusCode,400);
});
