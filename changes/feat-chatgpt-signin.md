---
whats_new: **Connect your AI** (Help, or Preferences > AI): one screen for the AI SculptForge works with, and what is sent to whom.
tour: none (an AI provider choice, no slide)
added: **Connect your AI** (Help, or Preferences > AI): the free service, your own API key, a model on this computer,
  Generate 3D and your own AI tool on one screen, with what is sent to whom. Also added: Sign in with ChatGPT (desktop),
  a provider in that screen. Guide: Brush Lab > Connect your own AI.
changed: The **OpenAI** provider is now called **OpenAI (GPT)**.
testers:
  - Help > Connect your AI: pick each provider; the text below says where your description goes. Close and the
    buttons to AI Brush, Generate 3D and Connect an AI tool (with its way back) all work.
  - With a ChatGPT Plus or Pro plan: Continue with ChatGPT, allow it in the browser, make a brush in AI Brush, then
    Sign out of ChatGPT. Restart between: you should still be signed in until you sign out.
---
Sign in with ChatGPT opens a 127.0.0.1 port while a sign-in is in progress (the owner approved it). Shipped quietly: no
highlight and no What's New line about it until someone has signed in with a real ChatGPT plan.
The one switch: `kOffered` in src/ai/ChatGpt.h.
