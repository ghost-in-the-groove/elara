# Chat study: asking Ghostnote in words

Date: 2026-12-01. The owner asked whether Ghostnote could have a chat in its own
window where the player picks the agent that answers (Claude Code, Codex,
Gemini CLI, OpenCode, or a model run on their own machine), which knows what
the program is showing at each moment, writes in the score and does from the
chat whatever the program can do, reusing what `ghostnote-cli` already does. They
asked for it before 1.0, built to use as few tokens as possible and to answer
as fast as possible. This study looks at the programs that already do part of
this, at the two protocols that join an agent to a program, and at what keeps
the tokens down. It gives the roadmap its section "The chat", the window its
strip of panels (`docs/roadmap.md`, "The interface") and the scope its line
(`docs/SCOPE.md`).

## 1. Method and limits

Web only: the specifications of the Model Context Protocol (MCP) and the Agent
Client Protocol (ACP), the pages and registries of the projects named in
section 10, Zed's documentation and JetBrains' announcements, and the
engineering notes on tools and context published by the makers of one of the
agents. None of the servers, libraries or agents below was tried by hand; what
is said of their tools and their state comes from their own pages and from
directories of MCP servers, and is to be checked before Ghostnote depends on any
of them. The limits in sections 5 and 6 are Ghostnote's own, set before the work
as every milestone's are, and are measured as the work goes.

## 2. Conclusion

1. **Two protocols, two jobs, one chat.** MCP lets an agent use a program's
   tools: Ghostnote is the server, the agent its client. ACP lets a program host
   an agent in its own window: Ghostnote is the client, the agent a process it
   starts. A chat panel in Ghostnote uses both: it hosts the agent over ACP and,
   when the session starts, hands it Ghostnote's tools over MCP. A third path, a
   loop of Ghostnote's own, talks to local models and API keys over the
   OpenAI-compatible chat API with the same tools.
2. **The tools live in the app, on the open song.** Every music program with
   MCP so far (MuseScore, Dorico, Ableton Live, REAPER) is driven from
   outside, through a process that talks to a plugin or a script inside the
   program. Ghostnote can serve its tools from the app itself, on the song the
   player sees, with the edits going through the same undo history as typing.
   Agents that only take a server they start themselves reach it through
   `ghostnote-cli mcp`, a relay to the running app.
3. **The vocabulary already exists.** `ghostnote-cli edit` has a step for almost
   every edit the app makes (`src/cli/README.md`), parsed in a library of its
   own (`ghostnote_cli_steps`) with messages that say what is wrong. The `edit`
   tool takes those steps, so the chat learns each new step with no code of
   its own.
4. **Tokens are spent by what Ghostnote sends, and Ghostnote decides that.** The tool
   list, the context with each message and the replies of the tools are most
   of what an agent reads. Few tools built around tasks, a compact notation,
   replies bounded by default and paged, the context of the caret instead of
   the song, and a tool list that never changes between turns keep it small
   (section 5).
5. **Nothing runs until the chat is used.** With the panel closed, Ghostnote holds
   nothing of it: no interface loaded, no thread, no process (section 6).

## 3. What exists

**MCP servers for music programs**, read for their tools and their bridges:

- **mcp-score** edits scores live in MuseScore, Dorico and Sibelius with about
  18 tools: reading the score, adding notes, changing measures, exporting. The
  closest to Ghostnote in what it does.
- **mcp-musescore** (MIT) drives MuseScore through a plugin that listens on a
  WebSocket.
- **dorico-mcp-server** drives Dorico from outside.
- **ableton-mcp**, the most used of them, talks over a socket to a script
  inside Live: the server outside, the program open.
- **reaper-mcp** drives REAPER through a Lua script that reads and writes
  files.

What they teach: each is a bridge built because its program was not made for
it, a second process and a plugin to keep in step with the program's
versions. Their tools are close to the program's own commands, and the useful
ones read and write a range of measures at once.

**ACP, for hosting agents in a program's own chat.** An open protocol started
by Zed and taken up by JetBrains: JSON-RPC over the agent's standard input and
output, with methods to start a session (handing the agent MCP servers),
send a prompt, stream the answer, ask the player's permission and cancel.
Zed, the JetBrains IDEs, Neovim and Emacs host agents with it, and a registry
lists the agents that speak it, among them Claude Code (through the
`claude-agent-acp` adapter), Codex CLI, Gemini CLI, GitHub Copilot CLI and
OpenCode. Zed's agent panel is the best model of a chat with a picker of
agents, permissions asked in the conversation and MCP servers handed to
whichever agent is chosen.

**Libraries for MCP in C++.** There is no official SDK in C++; those of the
community are cxxmcp (C++17, no dependencies, said to pass the conformance
tests), mcpp (the 2025-11-25 specification, alpha), cpp-mcp (MIT) and
gopher-mcp (Apache-2.0). There is no SDK for ACP in C++ either (the official
ones are in Rust and TypeScript); the protocol is small enough to write over
`QProcess` and the JSON reader Ghostnote already uses.

**Local models and API keys.** Ollama, LM Studio and llama.cpp's server answer
the OpenAI chat API with tool calls, and so do several providers' APIs. One
client for that API covers a model on the player's machine and a key of their
own.

**Keeping the tokens down.** The engineering notes on writing tools for agents
ask for few tools built around tasks rather than one per command, replies that
can be concise or detailed, paging, filtering and truncation with sensible
defaults, and error messages that say how to put the call right. The note on
code execution with MCP shows the cost of loading every tool's definition and
every intermediate result into the context, and answers it by disclosing tools
when they are needed and filtering data before the model sees it.

## 4. What Ghostnote takes

1. From mcp-score, the shape of the tools for a score: read a range, write a
   range, find, play, export.
2. From Zed, the chat: an agent picker, sign-in left to each agent's own CLI,
   permissions asked in the conversation, the agent's work shown as it goes.
3. From the notes on tools, the token rules of section 5.
4. Its own: the server inside the app on the live song, the edits as
   `ghostnote-cli edit` steps through the undo history, the context of the caret
   sent with each message, and one undo step for each turn.

What Ghostnote does not take: a bridge process for its own tools (the relay of
`ghostnote-cli mcp` only forwards bytes), a model or an account of its own, or a
server anywhere but the player's machine.

## 5. Tokens

The agent's provider counts the tokens; Ghostnote counts the bytes it sends, which
are what it decides. A token is about four bytes of English or of the compact
notation below. The limits:

1. **Few tools, a fixed list.** At most eight tools, their whole definition
   under 4 KB. The grammar of the edit steps is not in the definitions: it is a
   resource the agent reads when it needs it, by section, and the step parser's
   messages name the right form when a step is wrong.
2. **The context of the caret, not the song.** Each message carries a header
   of under 300 bytes: the song, the track and staff, the caret's measure and
   beat, the selection, the view. A summary of the song (title, tracks with
   their tunings, measures, sections, key, tempo) under 1 KB goes with the
   first message and again only when it changes. The header saves the round
   trip of asking where the player is. The whole song is sent only when the
   player widens the context to it.
3. **A compact notation.** Measures are read as one line per measure and
   staff, in the terms of the edit steps (string and fret, duration,
   techniques as short marks), at most a third of the bytes of `ghostnote-cli dump
   --json` for the same measures, and written back with the same steps. JSON
   only when the agent asks for it.
4. **Replies bounded and paged.** A tool's reply is under 4 KB by default and
   says how much more there is, with a cursor for the rest; the agent can ask
   for up to 32 KB. An edit replies with what changed (the measures, the
   validation issues it raised or cleared, the undo step's name), never with
   the song.
5. **One call for one intention.** The `edit` tool takes many steps in one
   call, applied as one undo step; `read` takes several tracks and a range;
   `find` filters in Ghostnote (a pitch, a technique, a section, an issue) and
   sends the matches, not the measures searched.
6. **Stable between turns.** The tool list and Ghostnote's instructions are the
   same byte for byte from one turn to the next (no clock, no counts, a fixed
   order), so the providers' prompt caches keep hitting; what changes goes
   after them.
7. **Measured.** A set of tasks (write four measures, add a drum fill,
   transpose a section, change a tuning, explain a passage, clear a validation
   issue) is replayed against Ghostnote's tools in the tests; the bytes sent and
   the tool calls of each are recorded in `docs/performance.md`, and a change
   that raises them says why.

## 6. Speed and the machine

1. **Closed, free.** With the chat closed, nothing of it is loaded: no QML, no
   thread, no process, no socket; the memory and the start-up time are as
   before (`ghostnote.py usage`).
2. **Open, quiet.** An open chat that is not working wakes nothing: no timer,
   no polling (the song's changes reach the context as the document's own
   signals). The panel opens in under 100 ms; it holds under 20 MB besides the
   agent's own process. The agent is started at the first message and stopped
   after ten idle minutes.
3. **Ghostnote's part of a turn is small.** A read answers in under 5 ms on the
   large song (release build); an edit costs what the same edit typed costs:
   one undo step, one layout, one sequence. The relay of `ghostnote-cli mcp` adds
   under 1 ms a call. Nothing of the chat runs on the audio thread.
4. **Fewer round trips.** The context header, the batched edits and the
   filtered finds save whole turns of the model, which are most of the time a
   request takes.
5. **Streaming without redrawing.** The answer is appended to its message as it
   arrives, at most once a frame; the score is laid out again only when an
   edit lands, and a long chat draws only the messages in view.

## 7. The window

Decided with the owner on 2026-12-01:

1. **A strip of panels at the right edge**, about 36 px wide, as JetBrains'
   tool window bars and VS Code's activity bar: at the top the panels docked at
   the right (the song and its tracks, the tuner, the chat), one at a time as
   now; at the bottom the views of the lower panel (the piano roll, the
   fretboard and keyboard, the chain and the rig). Each icon is lit while its
   panel is open and has its key and its command in the palette. The buttons
   of these panels leave the command bar, which keeps the transport and the
   practice tools. In a narrow window, one side panel at a time, as now. The
   strip only draws icons. Recorded in an ADR when it is built.
2. **The chat panel.** A header with the agent picker (Claude Code, Codex,
   Gemini CLI, OpenCode, a local model, an API key), a new chat and the
   history. Under it, a chip that shows exactly what goes with the message
   ("Riff · Guitar 2 · measures 12-16"), removed or widened to the track or
   the song with a click. Each action of the agent is one line ("4 measures
   edited", with its undo), the measures it changed are lit in the score, and
   the calls behind the line unfold on request. Permissions are asked in the
   conversation: allow once, always in this chat, deny; reading never asks;
   saving, exporting and opening files always ask. `@` names a place or a
   track (`@m12-16`, `@Bass`, `@Chorus`).
3. **Deep on demand** (`docs/interface.md`, principle 6): the panel's full
   view shows the tokens and the cost of each turn where the agent reports
   them, the bytes Ghostnote sent, the model, the permissions of each tool, the
   player's own instructions and the address to reach Ghostnote's tools from
   outside.
4. **From the command palette**, a sentence that is no command offers "Ask in
   the chat".

## 8. Safe and private

- Nothing leaves the machine until the player picks an agent and writes, and
  then only what the chip shows. The panel names where the message goes.
- Sign-in is each agent's own (its CLI's login); a key for an API is kept in
  the system's keychain, never in the settings or the song.
- Ghostnote offers its own tools only. Anything an agent asks to do outside them,
  such as running a command or writing a file, asks the player and is refused
  by default.
- A turn can be stopped at any time and is undone whole; a turn that fails
  leaves the song as it was. The song is never saved without the player's
  yes.
- Ghostnote's tools are reachable from outside only when the player turns that on,
  on the loopback or a local socket, with a token.
- No telemetry, no account, no server of Ghostnote's.

## 9. Left out

- A model of Ghostnote's own, or one shipped with it: the player brings theirs.
- Speech, audio made by a model, or a model reading the sound of a recording.
- The chat as a second editor: what it does goes through the same steps and
  the same undo as the rest of the app.

## 10. Sources

Protocols and hosts:

- Model Context Protocol, specification 2025-11-25:
  https://modelcontextprotocol.io/specification/2025-11-25
- Agent Client Protocol: https://agentclientprotocol.com and its registry,
  https://agentclientprotocol.com/registry
- Zed, ACP: https://zed.dev/acp; the registry:
  https://zed.dev/blog/acp-registry; external agents:
  https://zed.dev/docs/ai/external-agents; tool permissions:
  https://zed.dev/docs/ai/tool-permissions
- JetBrains and Zed on ACP:
  https://blog.jetbrains.com/ai/2025/10/jetbrains-zed-open-interoperability-for-ai-coding-agents-in-your-ide/;
  the registry in JetBrains' IDEs:
  https://blog.jetbrains.com/ai/2026/01/acp-agent-registry/
- ACP explained: https://dev.to/dmaxdev/agent-client-protocol-acp-connect-any-ai-agent-to-any-editor-2p0m
- The Rust SDK of ACP:
  https://docs.rs/crate/agent-client-protocol/0.5.0/source/README.md

Music programs over MCP:

- mcp-score: https://glama.ai/mcp/servers/tskovlund/mcp-score
- mcp-musescore:
  https://glama.ai/mcp/servers/@ghchen99/mcp-musescore/blob/88456968de2750cd3d90c1ef30cae30dd24f6d17/README.md
- dorico-mcp-server: https://pypi.org/project/dorico-mcp-server/
- ableton-mcp: https://github.com/ahujasid/ableton-mcp
- reaper-mcp: https://pypi.org/project/xdarkzx-reaper-mcp/
- A survey of music and audio MCP servers:
  https://dev.to/grove_chatforest/music-audio-production-mcp-servers-ableton-live-reaper-fl-studio-supercollider-spotify-4ig7

MCP in C++:

- cxxmcp: https://caomengxuan666.github.io/cxxmcp/api/
- mcpp: https://github.com/KotDath/mcpp
- cpp-mcp: https://project-awesome.org/r/hkr04-cpp-mcp
- gopher-mcp:
  https://awesome.ecosyste.ms/projects/github.com%2Fgophersecurity%2Fgopher-mcp

Local models:

- Ollama, OpenAI compatibility:
  https://docs.ollama.com/api/openai-compatibility; tool calling:
  https://docs.ollama.com/capabilities/tool-calling
- LM Studio, OpenAI compatibility:
  https://lmstudio.ai/docs/developer/openai-compat

Tokens and tools:

- Writing tools for agents:
  https://www.anthropic.com/engineering/writing-tools-for-agents
- Code execution with MCP:
  https://www.anthropic.com/engineering/code-execution-with-mcp
- Context engineering for agents:
  https://www.anthropic.com/engineering/effective-context-engineering-for-ai-agents
