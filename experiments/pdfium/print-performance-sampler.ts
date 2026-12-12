import { dlopen, FFIType, ptr } from "bun:ffi";
import { processGuiResources, processMemory } from "../../tests/winapi";

const sampleMs = 1;
const settleDelays = [2000, 5000] as const;

export type PrintSample = {
  from: number;
  to: number;
  privateBytes: number;
  workingSetBytes: number;
  gdi: number;
  user: number;
  handles: number;
};
type Capture = {
  samples: PrintSample[];
  settled: { delayMs: number; sample: PrintSample }[];
};
type Reply = { event: "ready"; frequency: number } | { event: "started" } | ({ event: "finished" } & Capture);

async function sampleProcess(pid: number) {
  const { symbols } = dlopen("kernel32.dll", {
    QueryPerformanceCounter: { args: [FFIType.ptr], returns: FFIType.bool },
    QueryPerformanceFrequency: { args: [FFIType.ptr], returns: FFIType.bool },
  });
  const slot = new BigInt64Array(1);
  const address = ptr(slot);
  if (!symbols.QueryPerformanceFrequency(address)) throw new Error("Cannot read QPC frequency");
  const frequency = Number(slot[0]);
  const ticks = () => {
    if (!symbols.QueryPerformanceCounter(address)) throw new Error("Cannot read QPC counter");
    return Number(slot[0]);
  };
  const sample = (): PrintSample => {
    const from = ticks();
    const { privateBytes, workingSetBytes } = processMemory(pid);
    const { gdi, user, handles } = processGuiResources(pid);
    return { from, to: ticks(), privateBytes, workingSetBytes, gdi, user, handles };
  };
  const reply = (value: Reply) => process.stdout.write(JSON.stringify(value) + "\n");
  let timer: ReturnType<typeof setInterval> | undefined;
  let samples: PrintSample[] = [];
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
        const finish = /^finish (\d+)$/.exec(command);
        if (!finish || !timer) throw new Error("Unexpected sampler command " + command);
        clearInterval(timer);
        timer = undefined;
        samples.push(sample());
        const release = Number(finish[1]);
        const settled: Capture["settled"] = [];
        for (const delayMs of settleDelays) {
          const target = release + (frequency * delayMs) / 1000;
          for (let left = target - ticks(); left > 0; left = target - ticks()) {
            await Bun.sleep(Math.ceil((1000 * left) / frequency));
          }
          settled.push({ delayMs, sample: sample() });
        }
        reply({ event: "finished", samples, settled });
      }
    }
  } finally {
    clearInterval(timer);
  }
}

type PrintSampler = {
  frequency: number;
  sampleMs: number;
  start(): Promise<void>;
  finish(release: number): Promise<Capture>;
};

export async function withPrintSampler(pid: number, measure: (sampler: PrintSampler) => Promise<void>) {
  const child = Bun.spawn([process.execPath, import.meta.path, String(pid)], {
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
      if (chunk.done) throw new Error("Print sampler stopped: " + (await stderr));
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
    if (ready.event !== "ready") throw new Error("Print sampler did not start");
    await measure({
      frequency: ready.frequency,
      sampleMs,
      async start() {
        if ((await send("start")).event !== "started") throw new Error("Print sampler did not begin recording");
      },
      async finish(release) {
        const report = await send("finish " + release);
        if (report.event !== "finished") throw new Error("Print sampler did not finish recording");
        return report;
      },
    });
  } finally {
    if (child.exitCode === null) child.kill();
    await child.exited;
  }
}

if (import.meta.main) {
  const pid = Number(process.argv[2]);
  if (
    process.platform !== "win32" ||
    process.env.GITHUB_ACTIONS !== "true" ||
    process.env.GITHUB_EVENT_NAME !== "workflow_dispatch" ||
    process.env.RUNNER_ENVIRONMENT !== "github-hosted" ||
    !Number.isInteger(pid) ||
    pid <= 0
  ) {
    throw new Error("Print sampler requires a GitHub-hosted Windows workflow and an app process ID");
  }
  await sampleProcess(pid);
}
