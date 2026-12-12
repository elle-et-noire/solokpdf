import { dlopen, FFIType, ptr } from "bun:ffi";
import { processGuiResources, processMemory } from "../../tests/winapi";

const defaultSampleMs = 1;
export const settleDelays = [2000, 5000] as const;

export type ProcessSample = {
  from: string;
  to: string;
  privateBytes: number;
  workingSetBytes: number;
  gdi: number;
  user: number;
  handles: number;
};
type SettledSample = { delayMs: number; sample: ProcessSample };
type Reply =
  | { event: "ready"; frequency: number }
  | { event: "started" }
  | { event: "stopped"; samples: ProcessSample[] }
  | { event: "settled"; samples: SettledSample[] };

export function readQpc(value: string): bigint {
  if (typeof value !== "string" || !/^\d+$/.test(value)) throw new Error("Invalid QPC tick " + value);
  const tick = BigInt(value);
  if (tick > 0x7fffffffffffffffn) throw new Error("QPC tick exceeds signed 64-bit range: " + value);
  return tick;
}

export function qpcMilliseconds(delta: bigint, frequency: number): number {
  const ticks = Number(delta);
  if (!Number.isSafeInteger(ticks)) throw new Error("QPC interval exceeds JavaScript integer precision");
  return (ticks / frequency) * 1000;
}

export function settleTarget(release: bigint, frequency: number, delayMs: number): bigint {
  return release + (BigInt(frequency) * BigInt(delayMs) + 999n) / 1000n;
}

export function sampleInterval(sample: ProcessSample, previousEnd: bigint) {
  const from = readQpc(sample.from);
  const to = readQpc(sample.to);
  if (from < previousEnd || to < from) throw new Error("Non-monotonic process sampler ticks");
  return { from, to };
}

export function openQpcClock() {
  const { symbols } = dlopen("kernel32.dll", {
    QueryPerformanceCounter: { args: [FFIType.ptr], returns: FFIType.bool },
    QueryPerformanceFrequency: { args: [FFIType.ptr], returns: FFIType.bool },
  });
  const slot = new BigInt64Array(1);
  const address = ptr(slot);
  if (!symbols.QueryPerformanceFrequency(address)) throw new Error("Cannot read QPC frequency");
  const frequency = Number(slot[0]);
  if (!Number.isSafeInteger(frequency) || frequency <= 0) throw new Error("Invalid QPC frequency");
  const ticks = () => {
    if (!symbols.QueryPerformanceCounter(address)) throw new Error("Cannot read QPC counter");
    return slot[0]!;
  };
  return { frequency, ticks };
}

async function sampleProcess(pid: number, sampleMs: number) {
  const { frequency, ticks } = openQpcClock();
  const sample = (): ProcessSample => {
    const from = ticks();
    const { privateBytes, workingSetBytes } = processMemory(pid);
    const { gdi, user, handles } = processGuiResources(pid);
    if (![privateBytes, workingSetBytes, gdi, user, handles].every((n) => Number.isSafeInteger(n) && n >= 0)) {
      throw new Error("Process counter exceeds JavaScript integer precision");
    }
    return { from: from.toString(), to: ticks().toString(), privateBytes, workingSetBytes, gdi, user, handles };
  };
  const reply = (value: Reply) => process.stdout.write(JSON.stringify(value) + "\n");
  let timer: ReturnType<typeof setInterval> | undefined;
  let samples: ProcessSample[] = [];
  let input = "";
  const decoder = new TextDecoder();
  reply({ event: "ready", frequency });
  try {
    for await (const chunk of Bun.stdin.stream()) {
      input += decoder.decode(chunk, { stream: true });
      let end: number;
      while ((end = input.indexOf("\n")) >= 0) {
        const command = input.slice(0, end);
        input = input.slice(end + 1);
        if (command === "start" && !timer) {
          samples = [sample()];
          timer = setInterval(() => samples.push(sample()), sampleMs);
          reply({ event: "started" });
          continue;
        }
        if (command === "stop" && timer) {
          clearInterval(timer);
          timer = undefined;
          samples.push(sample());
          reply({ event: "stopped", samples });
          continue;
        }
        const settle = /^settle (\d+)$/.exec(command);
        if (!settle || timer) throw new Error("Unexpected sampler command " + command);
        const release = readQpc(settle[1]!);
        const settled: SettledSample[] = [];
        for (const delayMs of settleDelays) {
          const target = settleTarget(release, frequency, delayMs);
          for (let left = target - ticks(); left > 0n; left = target - ticks()) {
            await Bun.sleep(Math.ceil(qpcMilliseconds(left, frequency)));
          }
          settled.push({ delayMs, sample: sample() });
        }
        reply({ event: "settled", samples: settled });
      }
    }
  } finally {
    clearInterval(timer);
  }
}

export type ProcessSampler = {
  frequency: number;
  sampleMs: number;
  start(): Promise<void>;
  stop(): Promise<ProcessSample[]>;
  settle(release: bigint): Promise<SettledSample[]>;
};

export async function withProcessSampler(
  pid: number,
  measure: (sampler: ProcessSampler) => Promise<void>,
  sampleMs = defaultSampleMs,
) {
  const child = Bun.spawn([process.execPath, import.meta.path, String(pid), String(sampleMs)], {
    stdin: "pipe",
    stdout: "pipe",
    stderr: "pipe",
  });
  const reader = child.stdout.getReader();
  const stderr = new Response(child.stderr).text();
  const decoder = new TextDecoder();
  let output = "";
  const receive = async (): Promise<Reply> => {
    for (;;) {
      const end = output.indexOf("\n");
      if (end >= 0) {
        const reply: Reply = JSON.parse(output.slice(0, end));
        output = output.slice(end + 1);
        return reply;
      }
      const chunk = await reader.read();
      if (chunk.done) throw new Error("Process sampler stopped: " + (await stderr));
      output += decoder.decode(chunk.value, { stream: true });
    }
  };
  const send = async (command: string) => {
    child.stdin.write(command + "\n");
    await child.stdin.flush();
    return receive();
  };
  try {
    const ready = await receive();
    if (ready.event !== "ready" || !Number.isSafeInteger(ready.frequency) || ready.frequency <= 0) {
      throw new Error("Process sampler did not provide a valid QPC frequency");
    }
    await measure({
      frequency: ready.frequency,
      sampleMs,
      async start() {
        if ((await send("start")).event !== "started") throw new Error("Process sampler did not begin recording");
      },
      async stop() {
        const report = await send("stop");
        if (report.event !== "stopped") throw new Error("Process sampler did not finish recording");
        return report.samples;
      },
      async settle(release) {
        const report = await send("settle " + release.toString());
        if (report.event !== "settled") throw new Error("Process sampler did not record post-release samples");
        return report.samples;
      },
    });
  } finally {
    if (child.exitCode === null) child.kill();
    await child.exited;
  }
}

if (import.meta.main) {
  const pid = Number(process.argv[2]);
  const sampleMs = Number(process.argv[3]);
  if (
    process.platform !== "win32" ||
    process.env.GITHUB_ACTIONS !== "true" ||
    process.env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
    process.env.RUNNER_ENVIRONMENT !== "github-hosted" ||
    !Number.isInteger(pid) ||
    pid <= 0 ||
    !Number.isSafeInteger(sampleMs) ||
    sampleMs <= 0
  ) {
    throw new Error("Process sampler requires a GitHub-hosted Windows workflow, app PID and sample interval");
  }
  await sampleProcess(pid, sampleMs);
}
