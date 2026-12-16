function __jes_cli_complete
    # -opc includes the command and complete prior tokens, not the current token.
    set -l words (commandline -opc)
    set -l prior
    if test (count $words) -gt 1
        set prior $words[2..-1]
    end
    set -l current ""
    set -l token (commandline -ct | string collect)
    if set -q token[1]
        set current "$token[1]"
    end
    # Pass an empty last argument as well when completing after a space.
    command jes-cli __complete $prior "$current"
end

complete -c jes-cli -f -a '(__jes_cli_complete)'
