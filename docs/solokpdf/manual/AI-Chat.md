# AI Chat

Ask an AI about your PDFs in a panel beside the document. SolokPDF runs a coding assistant you have installed (OpenAI Codex, Claude Code, Grok Build, Antigravity) or calls an OpenAI-compatible API, and lets you choose what each PDF sends.

**Press `Ctrl + Shift + A`, pick a provider, add a PDF with +, and ask.** At a glance:

- **Open or close:** `Ctrl + Shift + A`, **AI Chat** in the menu bar or the toolbar's AI Chat button.
- **Add a PDF:** **+** below the input.
- **Send / stop:** the arrow and square buttons inside the input.
- Click **+** beside the conversation title to start a new conversation.
- Choose **… → Details…** beside the conversation title to see what the provider can access and do.

## Open the chat

Press `Ctrl + Shift + A` or click **AI Chat** in the menu bar. The panel starts with the provider, then the conversation, then the input.

A conversation stays open while you switch or close PDF tabs, and works from Home. In Settings → Hotkeys, search for `AI Chat` to change the key, or for `Codex chat`, `Claude chat` and the other providers to open one directly.

## Pick a provider and model

Choose the provider at the top of the panel and the model below the question field. When available, **Reasoning effort** sits beside the model. The selected Codex model can omit the `gpt-` prefix. Open the list to see the full name.

While SolokPDF prepares attachments or waits for an answer, open the gear menu (**Chat options**) to review the settings sent with your question. You can change them after the turn ends.

### OpenAI Codex

Runs the `codex` CLI. Settings: `CodexBuild.Model`, `CodexBuild.Effort`, `CodexBuild.Models` (more models for the list), `CodexBuild.Sandbox` (0 read-only, 1 workspace-write, 2 full access) and `CodexBuild.Approval`; see [Let Codex outside its sandbox](#let-codex-outside-its-sandbox).

### Claude Code

Runs the `claude` CLI. Settings: `ClaudeCode.Model`, `ClaudeCode.Effort`, `ClaudeCode.Models` and `ClaudeCode.PermissionMode` (`settings`, `auto` or `bypassPermissions`).

The effort menu includes **XHigh**. Claude Code applies the levels supported by the selected model. [Claude Code effort levels](https://code.claude.com/docs/en/model-config#adjust-effort-level)

Note: Claude Code runs without the `PATH` folders that hold `pdftoppm`, so other tools there, such as TeX Live's, are not available to it.

### Grok Build

Runs the Grok Build CLI. Settings: `GrokBuild.Model`, `GrokBuild.Effort`, `GrokBuild.Models` and `GrokBuild.AlwaysApprove`.

### Antigravity

Runs the Antigravity CLI. Settings: `AntiGravity.Model`, `AntiGravity.Effort`, `AntiGravity.Models` and `AntiGravity.AutoApprove`.

### Custom AI

Calls an OpenAI-compatible Chat Completions API. Set `CustomAI.BaseURL` (such as `https://api.deepseek.com/v1`), `CustomAI.Model` and the environment variable that holds the key, `CustomAI.ApiKeyEnv` (default `CUSTOM_AI_API_KEY`). `CustomAI.Name` names it in the panel.

All of these are under **Settings → AI chat**. If a CLI is not installed, choosing it says so.

## Add PDFs to a question

To quote selected text, choose **Add Quote to AI Chat** on the selection toolbar. The same action is on annotation cards. It inserts the quote, document name and page into the question draft for you to review before sending.

To attach text, right-click the selection and choose **More Selection Actions → Attach Selection to AI Chat**. For an image, draw a rectangle on one page and click the paperclip on the selection toolbar. Codex and Claude Code can receive rectangle images.

On an annotation card, choose **Attach Annotation to AI Chat** to attach its quote and comment. Expand each excerpt above the question input to review its contents, page label and PDF version, or remove it before sending.

Click **+** below the input to add the current PDF. On Home, **+** shows the list of open PDFs. Use **AI Chat: Add PDF...** in the command palette to pick another open PDF. Each PDF gets a row above the input with its name, toggles and **×**.

**Full PDF** appears whenever **Path** is on, even with the row expanded. The CLI gets a copy of the entire file. To share only the text of page 2, turn off **Path**, turn on **Text** alone and enter `2`. Custom AI has no Path option.

Use the arrow beside a file name to collapse or expand its row. A collapsed row summarizes your choices. **Full PDF + p. 2** means the whole file plus the selected items for page 2. **Not sent** means every toggle is off. You can still remove the PDF with **×**. If you send with an invalid range, that row opens and the cursor returns to the range field.

- **Path** (link icon) gives a CLI provider a verified temporary copy of the selected PDF version.
- **Page no.** (#): the pages to look at.
- **Text**: the pages' text.
- **Image**: pictures of the pages. Codex and Claude Code only.

A toggle is filled when on; hover it to read its state. While Page no., Text or Image is on, a page range field sits before the toggles; empty means the page shown when you added the PDF.

- With a CLI provider, a saved PDF starts with Path alone when copying is allowed and there are no unsaved annotations. A PDF with unsaved annotations or no file on disk starts with Page no. and Text.
- Adding the same PDF again keeps its choices. **×** removes it.
- Text goes to Codex and Claude Code as a file in the conversation's folder, one `--- page N ---` line before each page. Custom AI gets the text in the message, up to 128 KiB; Grok Build and Antigravity up to 32,000 bytes. The chat names pages left out.
- `CustomAI.IncludeCurrentPage` turns Text on by default for Custom AI.

If a PDF closes or changes after you add it, its name's tooltip says so; add it again or remove it.

Path requires a local fixed drive where SolokPDF can create and delete a copy with the same access controls in the original PDF's folder. You can keep editing and saving the original while the provider reads the copy. The provider's sandbox and approval settings still apply.

Path attachments fail for network shares, WSL UNC paths such as `\\wsl.localhost`, Windows-encrypted (EFS) files and paths redirected through junctions or symbolic links. Changing the Codex approval setting leaves these requirements in place. If SolokPDF can't prepare the copy, it keeps your draft and attachments. Turn off Path and use Text or Image where available, or open a local copy and attach it.

Below each sent question, the attachment links show the PDFs' names, selected page ranges and options. Click a link to open the attached version at the first selected page. Path-only attachments show the file name and Path.

## Send, stop and paste images

- Send (arrow) and Stop (square) sit inside the input at its bottom right. The panel's keys: `CmdAIChatSend`, `CmdAIChatStop`, `CmdAIChatFocusInput`.
- The input grows as text wraps or you press `Shift + Enter`. It scrolls after ten lines, or sooner in a short panel. It shrinks when you delete text or send the question.
- In a short window, **Chat options** lets you show or hide the attached PDF rows.
- With Codex or Claude Code, paste a screenshot with `Ctrl + V`. Up to four images per message, 3 MiB each. Images with an empty question ask the provider to describe them.
- Tab moves through the panel's controls; `Space` flips a toggle.

## Follow citations and links

- Click an excerpt citation to preview it without moving the document. **Open in PDF** takes you to the cited page and frames the area when its location and version match. Use **Navigate Back** to return to the original view. If the version changed, you can choose to open the current page.
- Whole-PDF citations go to the cited page when that version is open or on disk.
- A link in a reply to a local PDF (`file:///C:/…/x.pdf#page=3`, or a path) opens it in SolokPDF at that page, switching to its tab if open. Other local files and network paths stay text; nothing is run.
- Other links open in your browser.

## Copy a reply

A message's copy button, or `Ctrl + C` on selected text, copies the Markdown source: formulas and citations as written.

## Manage conversations

- The title shows **New conversation** until you send the first question. Choose a title from the list to resume that conversation. If you switch away before sending, your draft is kept for the next new conversation.
- The title starts as a one-line excerpt from your first question. Claude Code uses Haiku and OpenAI Codex uses GPT-6 Luna to suggest a title in the background. Each gets one extra request with an excerpt from the first question. If it fails, the excerpt stays.
- Hover over the conversation title and click the pencil, or choose **… → Rename** (`CmdAIChatRename`). Press `Enter` or click the check mark to save, or press `Esc` to cancel. Your title takes priority over automatic naming. Wait for the reply to finish before renaming.
- **+** beside the title starts a conversation in the open PDF's folder. With no PDF open, it uses the conversation's own folder. When the list is limited to a working folder, click the folder button beside the provider to **Show All Folders**. Click it again to return to the current folder.
- **… → Details…** (`CmdAIChatDetails`) shows the attachments, permissions, and working folder. It also lets you archive, unarchive, or delete a saved conversation. Delete removes the SolokPDF history entry. The files in the working folder stay on disk.
- The archive button beside the provider appears when the current scope includes archived conversations. Click it to **Show Archived Conversations**. Click it again to return to active conversations.
- For CLI providers, **Working folder…** in **Details…** opens the picker in the current PDF's folder. With no PDF open, it starts in the conversation's working folder.

## Let Codex outside its sandbox

The permissions drop-down below the question shows both the Codex sandbox and the approval policy. Choose **Chat options → Sandbox** to change access. Use the permissions drop-down to change when Codex can ask for more access.

The eye means **Read-only**, the folder with a pen means **Workspace write**, and **Full** means **Full access**. Open the list or hover over the control for the full names.

- **Never ask** (default): it stays inside.
- **Ask on request**: the chat shows the request with **Allow once** and **Deny**, and the reply waits. `Esc` denies and Stop cancels. If Codex can't confirm the approval policy, the question stays in the input so you can retry.

`CodexBuild.WindowsSandbox` picks `elevated`, `unelevated` or `mxc`; empty follows Codex's `config.toml`.

**Check Codex access** (in Details…, or `CmdAIChatCheckCodexAccess`) runs `whoami`, `wsl -l -v` and a read of the shown PDF in Codex's sandbox and shows the results.

## Use the chat in a narrow window

When the window is too narrow for the document, the sidebar and the panel side by side, the panel moves below the document, full width. Drag the line between them to set its height. It moves back beside once the window is wide enough. Your draft and the conversation stay.

## Change its look

`AIChat.FontName`, `AIChat.FontSize`, `AIChat.LineSpacing`, `AIChat.MessagePadding` and `AIChat.Bubbles` set the transcript's text and boxes. In `AIChat.FontName`, separate fallback fonts with commas, in order of preference, for example `Georgia, Yu Mincho`. Each provider's `BgColor` sets its background.

## Tips

- Use Page no. and Text for a PDF with unsaved annotations.
- Use **Check Codex access** to diagnose Codex's sandbox permissions.
- Use one conversation per question to keep related replies in one history.

## See also

- [Settings](Settings.md): the AI chat category.
- [Search](Search.md#search-or-translate-the-selection): translate a selection with an AI CLI.
