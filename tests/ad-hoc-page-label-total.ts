import { writeFileSync } from "node:fs";
import { assemblePdf, pollUntil, runStandalone, tmpPath } from "./util.ts";
import { killAndWait, launchControlled } from "./win-automation.ts";

export async function testit(): Promise<void> {
  const path = tmpPath("page-label-total.pdf");
  writeFileSync(
    path,
    assemblePdf([
      "<< /Type /Catalog /Pages 2 0 R /PageLabels << /Nums [0 << /S /r >> 1 << /S /D /St 2 >>] >> >>",
      "<< /Type /Pages /Count 2 /Kids [3 0 R 4 0 R] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
      "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 400] >>",
    ]),
    "latin1",
  );

  for (const [page, total] of [
    [1, " (1 / 2)"],
    [2, " / 2"],
  ] as const) {
    const { proc, client } = await launchControlled(["-page", String(page), path]);
    try {
      await pollUntil(
        () => client.virtTree(),
        (controls) => controls.some((ctrl) => ctrl.text === total),
        { error: `Page ${page}: expected toolbar suffix ${JSON.stringify(total)}` },
      );
    } finally {
      await client.quit().catch(() => {});
      client.close();
      await killAndWait(proc);
    }
  }
}

if (import.meta.main) {
  await runStandalone(testit);
}
