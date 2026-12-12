import { strict as assert } from "node:assert";
import {
  chmodSync,
  copyFileSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  writeFileSync,
} from "node:fs";
import { join } from "node:path";
import { ControlCommand, type ControlClient } from "./control.ts";
import { verifyPdfSignature, writeTestPfx, type TestCert } from "./pki.ts";
import { APP_NAME, assemblePdf, cmdId, pollUntil, runStandalone, tmpPath, USE_NG } from "./util.ts";
import { killAndWait, launchControlled, sendCommandAsync } from "./win-automation.ts";
import { findTopWindow, isWindowVisible, postMessage, WM_CLOSE } from "./winapi.ts";

const password = "sign-rollback-test";
const stage = { widget: 1, options: 2, registered: 3, digest: 4, noJournal: 5, busyJournal: 6, writeDigest: 7 };
type Mode = "clean" | "dirty" | "redo" | "pending" | "saved" | "malformed";

async function query(client: ControlClient, ...args: (string | number)[]): Promise<string> {
  const res = await client.request(ControlCommand.TestCurrentPdf, args);
  if (res[0] !== 0) throw new Error(String(res[1]));
  const text = String(res[1]);
  if (text.includes("ERROR") || text === "no-editor") throw new Error(text);
  return text;
}

function fixture(existing: boolean, mode: Mode, annotationFlags = 0): string {
  const sig = existing ? "6 0 R" : "";
  const fields = mode === "malformed" ? "7" : `[4 0 R ${sig}]`;
  return assemblePdf([
    `<< /Type /Catalog /Pages 2 0 R /AcroForm << /Fields ${fields} /DR << /Font << /Helv 7 0 R >> >> >> >>`,
    "<< /Type /Pages /Count 1 /Kids [3 0 R] >>",
    `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Annots [4 0 R 5 0 R ${sig}] >>`,
    "<< /Type /Annot /Subtype /Widget /FT /Tx /T (text) /V (ORIGINAL) /Rect [50 300 300 350] /P 3 0 R /F 4 /DA (/Helv 18 Tf 0 g) >>",
    `<< /Type /Annot /Subtype /Text /Rect [400 400 420 420] /Contents (keep annotation) /F ${annotationFlags} >>`,
    "<< /Type /Annot /Subtype /Widget /FT /Sig /T (CEO) /Rect [50 50 250 130] /P 3 0 R /F 4 /Lock << /Action /Include /Fields [(text)] /P 2 >> >>",
    "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>",
  ]);
}

function count(state: string, name: string): number {
  const value = new RegExp(`\\b${name}=(\\d+)`).exec(state);
  if (!value) throw new Error(`missing ${name}: ${state}`);
  return Number(value[1]);
}

function verifySignedRevisions(path: string, cert: TestCert, expected: number) {
  const bytes = readFileSync(path);
  const ranges = [...bytes.toString("latin1").matchAll(/\/ByteRange\s*\[\s*\d+\s+\d+\s+(\d+)\s+(\d+)\s*\]/g)];
  const ends = [...new Set(ranges.map((m) => Number(m[1]) + Number(m[2])))].sort((a, b) => a - b);
  assert.equal(ends.length, expected, `lost signature: ${ends}`);
  assert.equal(ends.at(-1), bytes.length);
  for (const end of ends) {
    const revision = `${path}.revision.pdf`;
    writeFileSync(revision, bytes.subarray(0, end));
    verifyPdfSignature(revision, cert);
  }
}

async function checkSaveFailure(
  engine: string,
  failure: "cancel" | "digest" | "second-digest" | "publish",
  certPath: string,
  cert: TestCert,
): Promise<string | null> {
  const name = `${engine}-${failure}`;
  const dir = mkdtempSync(tmpPath(`sign-save-${name}-`));
  const source = join(dir, "source.pdf");
  const inPlace = failure === "second-digest";
  const digestFailure = failure === "digest" || inPlace;
  const dest = inPlace ? source : join(dir, "signed.pdf");
  const revision = fixture(false, "dirty");
  writeFileSync(source, revision, "latin1");
  const log = join(dir, "app.log");
  const { proc, client, frame } = await launchControlled(["-appdata", dir, "-log-to-file", log, source], {
    env: { SOLOKPDF_ENGINE: engine },
  });
  try {
    await client.waitForRenderIdle();
    assert.equal((await client.setFormField(1, 0, "KEPT"))[0], 0);
    if (inPlace) {
      assert.match(await query(client, "sign", certPath, password, "", "", 0), /^ok=1/);
    }
    assert.match(
      await query(client, "sign", certPath, password, "", "", digestFailure ? stage.writeDigest : 0),
      /^ok=1/,
    );
    const prepared = await query(client, "sign-state");
    assert.equal(count(prepared, "pending"), inPlace ? 2 : 1);
    assert.match(prepared, /\/V\s*\(KEPT\)/);
    if (failure === "cancel") {
      const saving = sendCommandAsync(frame, cmdId("CmdSaveAnnotationsNewFile"));
      void saving.catch(() => {});
      const dialog = await pollUntil(() => findTopWindow(proc.pid, "#32770"), isWindowVisible);
      postMessage(dialog, WM_CLOSE, 0, 0);
      await saving;
      assert.equal(await query(client, "sign-state"), prepared);
      assert.ok(!existsSync(join(dir, "source Copy.pdf")));
    } else if (digestFailure) {
      if (!inPlace) copyFileSync(source, dest);
      const before = readdirSync(dir).sort();
      assert.equal(await query(client, "sign-save", dest), "save-failed");
      assert.match(readFileSync(log, "utf8"), /injected signature write failure/);
      assert.deepEqual(readdirSync(dir).sort(), before);
    } else {
      copyFileSync(source, dest);
      const before = readdirSync(dir).sort();
      chmodSync(dest, 0o444);
      try {
        assert.equal(await query(client, "save-copy", dest), "saved=0");
      } finally {
        chmodSync(dest, 0o666);
      }
      assert.match(readFileSync(log, "utf8"), /cannot replace PDF/);
      assert.equal(readFileSync(dest, "latin1"), revision);
      assert.deepEqual(readdirSync(dir).sort(), before);
    }
    assert.equal(readFileSync(source, "latin1"), revision);
    const after = await query(client, "sign-state");
    assert.match(after, /\/V\s*\(KEPT\)/);
    const destinationPreserved = !existsSync(dest) || readFileSync(dest, "latin1") === revision;
    const retry = await query(client, failure === "publish" ? "save-copy" : "sign-save", dest);
    const issues: string[] = [];
    if (after !== prepared) issues.push(`prepared state changed (pending=${count(after, "pending")})`);
    if (!destinationPreserved) issues.push("failed save changed the destination");
    if (retry !== (failure === "publish" ? "saved=1" : "saved")) issues.push(`retry returned ${retry}`);
    try {
      verifySignedRevisions(dest, cert, inPlace ? 2 : 1);
      if (failure !== "publish") {
        assert.equal(readFileSync(dest, "latin1").slice(0, revision.length), revision);
      }
    } catch (err) {
      issues.push(`retry signature: ${(err as Error).message}`);
    }
    console.log(
      `${name}: pending=${count(after, "pending")} dirty=${count(after, "dirty")} destination-preserved=${destinationPreserved} retry=${retry}`,
    );
    return issues.length ? `${name}: ${issues.join(", ")}` : null;
  } finally {
    client.close();
    await killAndWait(proc);
  }
}

export async function testit(): Promise<void> {
  if (USE_NG) {
    console.log("sign-rollback: skips ng's different control protocol");
    return;
  }
  const dir = tmpPath("sign-rollback");
  mkdirSync(dir, { recursive: true });
  const certPath = join(dir, "signer.pfx");
  const cert = writeTestPfx(certPath, "Sign Rollback", password);
  if (process.argv.includes("--print-snapshot-only")) {
    for (const engine of ["mupdf", "pdfium"]) {
      const inkByFlag: number[] = [];
      for (const printFlag of [0, 4]) {
        const appdata = mkdtempSync(tmpPath(`print-snapshot-${engine}-`));
        const source = join(appdata, "form.pdf");
        const bytes = Buffer.from(fixture(false, "dirty", printFlag), "latin1");
        writeFileSync(source, bytes);
        const { client, proc } = await launchControlled(["-appdata", appdata, source], {
          env: { SOLOKPDF_ENGINE: engine },
        });
        try {
          await client.waitForRenderIdle();
          const printInk = async (...args: string[]) => count(await query(client, "print-page", 1, ...args), "ink");
          const initial = await printInk();
          const edit = "WWWWWWWWWWWWWWWWWW";
          assert.equal((await client.setFormField(1, 0, edit))[0], 0);
          const editedState = await query(client, "sign-state");
          const edited = await printInk();
          assert.ok(edited > initial, `${engine}: print lost the edited form`);
          inkByFlag.push(edited);
          assert.equal(await query(client, "sign-state"), editedState);
          assert.equal(await printInk("undo"), edited, `${engine}: Undo changed an existing print copy`);
          assert.equal(await printInk(), initial);

          assert.equal((await client.setFormField(1, 0, edit))[0], 0);
          assert.match(await query(client, "sign", certPath, password, "", "", 0), /^ok=1/);
          const pending = await query(client, "sign-state");
          assert.equal(count(pending, "pending"), 1);
          const signedPrint = await query(client, "print-page", 1, "signature-state", 50, 442, 250, 50);
          assert.equal(count(signedPrint, "signed"), 0, `${engine}: prepared signature appeared in print`);
          assert.ok(count(signedPrint, "ink") > 0, `${engine}: prepared signature left the form blank`);
          assert.ok(signedPrint.includes(edit), `${engine}: prepared signature lost the edited form`);
          assert.equal(await query(client, "sign-state"), pending);
          assert.deepEqual(readFileSync(source), bytes);
          await client.resolveUnsavedChanges("discard");
        } finally {
          client.close();
          await killAndWait(proc);
        }
      }
      assert.ok(inkByFlag[1]! > inkByFlag[0]!, `${engine}: print ignored the annotation's Print flag`);
      console.log(`${engine}: print snapshot preserved form, annotation flags and pending signature`);
    }
    return;
  }
  if (process.argv.includes("--save-failures-only")) {
    assert.equal(APP_NAME, "SolokPDF");
    const issues: string[] = [];
    for (const engine of ["mupdf", "pdfium"]) {
      for (const failure of ["cancel", "digest", "second-digest", "publish"] as const) {
        const issue = await checkSaveFailure(engine, failure, certPath, cert);
        if (issue) issues.push(issue);
      }
    }
    if (issues.length) throw new Error(issues.join("\n"));
    return;
  }
  const broken = join(dir, "broken.png");
  writeFileSync(broken, "broken PNG");

  for (const engine of ["mupdf", "pdfium"]) {
    for (const existing of [false, true]) {
      for (const mode of ["clean", "dirty", "redo", "pending", "saved", "malformed"] as Mode[]) {
        if (mode === "malformed" && existing) continue;
        const name = `${engine}-${existing}-${mode}`;
        const source = join(dir, `${name}.pdf`);
        const saved = join(dir, `${name}-signed.pdf`);
        writeFileSync(source, fixture(existing, mode), "latin1");
        const { proc, client } = await launchControlled(["-appdata", dir, source], {
          env: { ...process.env, SOLOKPDF_ENGINE: engine },
        });
        try {
          await client.waitForRenderIdle();
          if (mode !== "clean" && mode !== "malformed") {
            const edit = await client.setFormField(1, 0, "KEPT");
            if (edit[0] !== 0) throw new Error(`edit: ${edit[1]}`);
          }
          if (mode === "redo") {
            await client.setFormField(1, 0, "FUTURE");
            await client.request(ControlCommand.TestInvokeCommand, ["CmdUndo"]);
          }
          if (mode === "pending" || mode === "saved") {
            const signed = await query(client, "sign", certPath, password, "", "", 0);
            if (!signed.startsWith("ok=1")) throw new Error(signed);
            if (mode === "saved") {
              if ((await query(client, "sign-save", source)) !== "saved") throw new Error("initial save failed");
              await client.request(ControlCommand.TestInvokeCommand, ["CmdReloadDocument"]);
              await client.waitForRenderIdle();
            }
          }
          const before = await query(client, "sign-state");
          if (mode === "redo" && count(before, "steps") <= count(before, "pos")) throw new Error(`no redo: ${before}`);
          if (mode === "pending" && count(before, "pending") !== 1) throw new Error(`no pending signer: ${before}`);
          if (mode === "saved" && (count(before, "pending") !== 0 || count(before, "dirty") !== 0))
            throw new Error(`initial signature not saved: ${before}`);
          const field = existing ? "CEO" : "";
          const failures: [string, string, string, number][] =
            mode === "malformed"
              ? [[password, "", "", 0]]
              : [
                  ["wrong-password", "", field, 0],
                  [password, broken, field, 0],
                  [password, join(dir, "missing.png"), field, 0],
                  [password, "", "missing-field", 0],
                  [password, "", field, stage.noJournal],
                  [password, "", field, stage.busyJournal],
                ];
          if (mode !== "malformed" && count(before, "faults")) {
            for (const fault of [stage.widget, stage.options, stage.registered, stage.digest])
              failures.push([password, "", field, fault]);
          }
          for (const [pw, image, target, fault] of failures) {
            const result = await query(client, "sign", certPath, pw, image, target, fault);
            if (!result.startsWith("ok=0")) throw new Error(`${name}: expected failure: ${result}`);
            if (fault > 0 && fault <= stage.digest && !result.includes("injected"))
              throw new Error(`wrong failure: ${result}`);
            const after = await query(client, "sign-state");
            if (before !== after)
              throw new Error(`${name} fault=${fault}: changed state\nBEFORE ${before}\nAFTER ${after}`);
          }
          if (mode === "malformed") {
            console.log(`${name}: creation failure rolled back`);
            continue;
          }
          if (mode === "redo") {
            await client.request(ControlCommand.TestInvokeCommand, ["CmdRedo"]);
            if (!/\/V\s*\(FUTURE\)/.test(await query(client, "sign-state"))) throw new Error("lost redo contents");
            await client.request(ControlCommand.TestInvokeCommand, ["CmdUndo"]);
            if (before !== (await query(client, "sign-state"))) throw new Error("undo after redo changed state");
          }
          const retry = await query(client, "sign", certPath, password, "", field, 0);
          if (!retry.startsWith("ok=1")) throw new Error(`retry: ${retry}`);
          const prepared = await query(client, "sign-state");
          if (
            count(prepared, "dirty") !== 1 ||
            count(prepared, "pos") !== count(before, "pos") + 1 ||
            count(prepared, "pending") !== count(before, "pending") + 1
          )
            throw new Error(`retry state: ${prepared}`);
          const failedSave = await query(client, "sign-save", join(dir, "absent", "cannot-save.pdf"));
          if (failedSave !== "save-failed" || prepared !== (await query(client, "sign-state")))
            throw new Error("failed save lost prepared signature");
          copyFileSync(source, saved);
          if ((await query(client, "sign-save", saved)) !== "saved") throw new Error("save failed");
          verifySignedRevisions(saved, cert, mode === "pending" || mode === "saved" ? 2 : 1);
          console.log(`${name}: ${failures.length} failures restored; retry saved and verified`);
        } finally {
          client.close();
          await killAndWait(proc);
        }
      }
    }
  }
}

if (import.meta.main) await runStandalone(testit);
