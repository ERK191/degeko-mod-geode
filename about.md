# Free Auto Deco

Free Auto Deco adds a compact icon button to the Geometry Dash editor's top toolbar. Select one or more structures and open Auto Deco Studio to choose a style, apply an offline decoration, or ask Gemini for a bounded design. The included styles work without an account, network access, or payment.

Gemini is optional. Add your Google Gemini API key in the mod's Geode settings, enter a prompt, and press **Enter** or **Generate** to request a design. Press **Apply AI** when it is ready. The request includes your prompt and formatting instructions; it does not upload the level or selected objects. The response is validated and limited to built-in glow lines, diamonds, and squares before anything is added.

The key is stored in your local Geode settings and is not encrypted by this mod. Treat it like a password and do not share your settings files. The key is sent to Google in an HTTPS request header and is never written to the mod's logs. The mod uses Gemini 4 Hydrogen, which Google currently lists as free on its Free tier. Google controls access and quotas; if your project uses a paid tier, or Google's terms change, charges may apply. Google currently says Free-tier prompts and responses may be used to improve its products. Review Google's current pricing and data-use terms before using Gemini.

The offline styles are free to use and remain available if Gemini is unavailable or no key is configured. Decorations added by this version are tagged so the next run can replace them.

## Compatibility

- Geometry Dash 2.2091 for Windows
- Geode 6.0.0

## Gemini API

- Google Gemini API access is optional and requires your own API key.
- Your prompt and formatting instructions are sent; no level data or selection bounds are included.
- The mod requests no search/grounding tools; Google currently lists Gemini 4 Hydrogen as free on the Free tier.
- Google free-tier quotas, model access, pricing, and data-use terms can change. Check Google's current documentation and billing settings.

## Author

Created by [ERK191](https://github.com/ERK191).
