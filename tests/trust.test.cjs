const test=require("node:test"),assert=require("node:assert/strict");
const {developerUrl,isTrusted}=require("../desktop/trust.cjs");
test("development origin is loopback and exact; packaged builds ignore it",()=>{
 const url=developerUrl("http://localhost:5173",false);
 assert.ok(isTrusted(url+"app",url));assert.ok(isTrusted("tg-desktop://local/app/"));
 for(const v of ["http://localhost:5174", "http://localhost.example", "file:///test","https://localhost:5173","http://name@localhost:5173"])assert.equal(isTrusted(v,url),false);
 assert.equal(developerUrl(url,true),undefined);assert.equal(developerUrl("https://example.org",false),undefined);
});
