// The app's `status` is a CONNECTION status, not "the last command worked".
//
// Reported symptom that made this a rule: converting a dense mesh is refused
// (the core answers with an error event, correctly), and the whole ribbon went
// grey and stayed grey — `AppTopBar` passes `disabled={status !== "connected"}`
// — so the app looked crashed. Nothing restored the status because the refused
// command sends no follow-up commands, and so produces no event afterwards.
import { describe, expect, it } from "vitest";

import type { CoreMessage } from "@/types";

import { getStatusFromMessage } from "./cadCoreStore";

const refused = {
  id: "cmd-1",
  type: "error",
  payload: {
    code: "INVALID_COMMAND",
    message:
      "This mesh has 36960 triangles, more than the 20000 that can be merged into CAD faces.",
  },
} as unknown as CoreMessage;

describe("core status", () => {
  it("keeps the app connected when a command is refused", () => {
    expect(getStatusFromMessage(refused, "connected")).toBe("connected");
  });

  it("does not resurrect a stopped core from a command error", () => {
    // A core that never said hello stays as it was; only a real connection
    // failure (onCadCoreError / reportCoreError) or a hello moves this.
    expect(getStatusFromMessage(refused, "starting")).toBe("starting");
  });

  it("a core event re-asserts connected", () => {
    const log = {
      type: "log",
      payload: { level: "info", message: "x", source: "cad_core" },
    } as unknown as CoreMessage;
    expect(getStatusFromMessage(log, "error")).toBe("connected");
  });

  it("events it does not know keep the previous status", () => {
    const other = { type: "selection_changed" } as unknown as CoreMessage;
    expect(getStatusFromMessage(other, "connected")).toBe("connected");
  });
});
