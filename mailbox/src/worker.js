// The part that is special to Cloudflare. It hands every call to the right
// Durable Object: a small program with its own storage.
//
//   Box   one for every box. Keeps the encrypted photos and deletes old ones
//   Desk  only one. Checks the owner's password and knows which boxes exist

import { DurableObject } from "cloudflare:workers";
import { BOXES, KEEP_MS } from "./limits.js";
import { answerItems, answerOwner, error, findCall, Guard, passwordProblem } from "./mailbox.js";
import { page } from "./page.js";
import { SqliteBox } from "./store.js";

export default {
  async fetch(request, env) {
    const problem = passwordProblem(env.MAILBOX_PASSWORD);
    const { pathname } = new URL(request.url);
    if (pathname === "/" && request.method === "GET") return page(problem);
    if (!pathname.startsWith("/v1/")) return error("not_found");
    if (problem) return error("not_ready", problem);

    const call = findCall(request);
    if (!call) return error("not_found");
    try {
      const place = call.who === "owner" ? env.DESK.getByName("desk") : env.BOX.getByName(call.box);
      return await place.fetch(request);
    } catch (failure) {
      // For example when the free plan's limit for today is used up.
      console.error(failure);
      return error("try_later");
    }
  },
};

export class Box extends DurableObject {
  store = new SqliteBox(this.ctx.storage);

  async fetch(request) {
    const answer = await answerItems(request, this.store);
    if (answer.ok) await this.planCleanUp();
    return answer;
  }

  setTokens(tokens) {
    this.store.setTokens(tokens);
  }

  clear() {
    return this.store.clear();
  }

  // Cloudflare calls this at the time set below.
  async alarm() {
    this.store.removeOld(Date.now() - KEEP_MS);
    await this.planCleanUp();
  }

  /** Sets the alarm for the day the oldest photo has waited long enough. */
  async planCleanUp() {
    const [oldest] = this.store.list(1);
    if (!oldest) return;
    const due = oldest.added + KEEP_MS;
    const planned = await this.ctx.storage.getAlarm();
    if (planned === null || planned > due) await this.ctx.storage.setAlarm(due);
  }
}

export class Desk extends DurableObject {
  guard = new Guard();

  fetch(request) {
    return answerOwner(request, this, this.env.MAILBOX_PASSWORD, this.guard);
  }

  boxes() {
    return this.ctx.storage.kv.get("boxes") ?? [];
  }

  hasBox(name) {
    return this.boxes().includes(name);
  }

  addBox(name) {
    if (this.hasBox(name)) return true;
    if (this.boxes().length >= BOXES) return false;
    this.ctx.storage.kv.put("boxes", [...this.boxes(), name]);
    return true;
  }

  forgetBox(name) {
    this.ctx.storage.kv.put("boxes", this.boxes().filter((other) => other !== name));
  }

  open(name) {
    return this.env.BOX.getByName(name);
  }
}
