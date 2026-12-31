# nas coal

1. Extract the macro:
   ```console
   olevba -c gem_collection.pptm
   ```
2. Copy the Base64 value assigned to `encoded` in `MediaCache.bas`, without its quotes.
3. In CyberChef, apply **From Base64**, then **Decode text** with **UTF-16LE (1200)**.
4. The decoded PowerShell text starts with:
   ```powershell
   $campaign = 'sun{yup_issa_gem}'
   ```

Flag: `sun{yup_issa_gem}`
