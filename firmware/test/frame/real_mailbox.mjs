// The real rules of the mailbox (mailbox/src) on this computer, for the frame's
// tests. Prints its port.
import { createServer } from "node:http";
import { answerItems, answerOwner, findCall, Guard } from "../../../mailbox/src/mailbox.js";
import { MemoryDesk } from "../../../mailbox/test/memory-store.js";

const password = process.argv[2], desk = new MemoryDesk(), guard = new Guard();
const server = createServer(async (from, to) => {
  const parts = [];
  for await (const part of from) parts.push(part);
  const hasBody = from.method !== "GET" && from.method !== "HEAD" && parts.length;
  const request = new Request(`http://127.0.0.1${from.url}`, { method: from.method, headers: from.headers, body: hasBody ? Buffer.concat(parts) : undefined });
  const call = findCall(request);
  const answer = !call ? new Response(null, { status: 404 }) :
    await (call.who === "owner" ? answerOwner(request, desk, password, guard) : answerItems(request, desk.open(call.box)));
  const body = Buffer.from(await answer.arrayBuffer());
  to.writeHead(answer.status, { ...Object.fromEntries(answer.headers), "Content-Length": body.length, Connection: "close" });
  to.end(body);
});
server.listen(0, "127.0.0.1", () => console.log(server.address().port));
