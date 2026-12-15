---
whats_new: **Connect your AI** (Help, or Preferences > AI): one screen for the AI SculptForge works with, and what is sent to whom. New: **Sign in with ChatGPT** lets the AI Brush use your ChatGPT Plus or Pro plan, with no API key.
highlight: Sign in with ChatGPT and Connect your AI
tour: none (an AI provider choice, no slide)
added: **Sign in with ChatGPT** (desktop): the AI Brush can use your own ChatGPT plan through OpenAI's sign-in for
  open-source apps, with no API key; OpenAI decides which plans and accounts qualify. Sign out is under your name.
added: **Help > Connect your AI**: the free service, your ChatGPT plan, your own API key, a model on this computer,
  Generate 3D and your own AI tool on one screen, with what is sent to whom. Guide: Brush Lab > Connect your own AI.
changed: The **OpenAI** provider is now called **OpenAI (GPT)**.
testers:
  - Help > Connect your AI: pick each provider; the text below says where your description goes. Close and the
    buttons to AI Brush, Generate 3D and Connect an AI tool (with its way back) all work.
  - With a ChatGPT Plus or Pro plan: Continue with ChatGPT, allow it in the browser, make a brush in AI Brush, then
    Sign out of ChatGPT. Restart between: you should still be signed in until you sign out.
---
Sign in with ChatGPT opens a 127.0.0.1 port while a sign-in is in progress: owner OK needed before it lands.
The one switch: `kOffered` in src/ai/ChatGpt.h.
