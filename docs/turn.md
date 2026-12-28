[NEXO BO1](../README.md) / [Online](play.md#optional-turn) / Optional TURN

# Add a TURN route to a private room

Skip this page to use the default direct and itty.ws routes. A TURN server can add a UDP relay after the host and guest make contact. Either side can supply access. Everyone still joins with the host's link.

## Use credentials you already have

Close the room. In the installer select **TURN…** and enter a trusted provider's server, UDP port, TURN username and password. Save the settings and create a new room with **Automatic** enabled. Check **F1** after a guest joins. To remove the saved credential choose **TURN… → Remove access**. Restoring the game and clearing the credential are separate actions.

## Optional Turnix Free setup for a host operator

Only use this with your own Free project and a trusted Windows console. Check the [current plan](https://turnix.io/) and [traffic limits](https://turnix.io/docs/concepts/usage-limits) first. If a card or payment is required, skip this option. NEXO includes no hosted TURN service.

1. Close the room. Review [the standalone helper](../tools/turnix_free.py) in the source download. It requires Python 3.11 or newer. In the `tools` folder, run `python -I -B turnix_free.py`.
2. Confirm with `FREE`. Use the hidden prompt for the private project token. Keep [administrative keys](https://turnix.io/docs/api-reference/authentication) out of command arguments, chat, installers, repositories and game files.
3. The helper checks [current usage](https://turnix.io/docs/api-reference/usage) over HTTPS. It requests [temporary credentials](https://turnix.io/docs/api-reference/credentials) only when the provider confirms the Free plan, disabled overages and remaining quota. It requests 12 hours. Check the returned expiration time.
4. Success replaces this user's existing `NEXO-BO1-TURN` entry in Windows Credential Manager. Only the temporary relay credential is stored, for the current Windows sign-in session. Start a new room. Renew the credential before making new connections after expiry.

The helper runs separately from the game. Its checks were tested with simulated provider responses. Live TURN tests used a local relay. [Earlier TURN tests in 1.3.2](validation-1.3.2.md)

## Para el anfitrión en español

Puedes jugar sin configurar TURN. Si ya tienes usuario y contraseña de un retransmisor UDP autorizado, sigue la [guía en español](guia-1.3.12.md#privacidad-y-turn-opcional).

Para la opción de Turnix Free, revisa las condiciones actuales y evita planes que pidan tarjeta o pagos. Solo el responsable de un proyecto propio debe ejecutar la herramienta. Cierra la sala y abre una consola privada en la carpeta `tools` del código fuente. Con Python 3.11 o posterior ejecuta `python -I -B turnix_free.py`. Confirma con `FREE` e introduce el token únicamente en la entrada oculta. Nunca lo compartas ni lo escribas en el instalador.

La herramienta verifica el plan, el saldo y la ausencia de cargos por exceso antes de pedir una credencial de 12 horas. Si tiene éxito, reemplaza el acceso TURN local en Windows. Revisa el vencimiento indicado y abre una sala nueva en **Automática**. Al cerrar sesión en Windows se elimina la credencial temporal. Si no se puede confirmar el plan, sigue jugando con P2P e itty.ws.
