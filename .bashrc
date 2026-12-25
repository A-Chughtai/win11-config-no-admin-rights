# Interactive Git Bash settings. The prompt is in ~/.config/git/git-prompt.sh.
#
# Process starts are very slow on this machine, so avoid $(...), pipes and
# external programs here: each one delays every new shell.

[[ $- == *i* ]] || return

[[ -n $LANG ]] || export LANG=en_US.UTF-8

# Windows Terminal starts a non-login shell, which skips the slow /etc/profile.
# Set the useful parts of it here.
if ! shopt -q login_shell && [[ -z $MINGW_PREFIX ]]; then
	export MSYSTEM=${MSYSTEM:-MINGW64}
	export MINGW_PREFIX=/mingw64 MSYSTEM_PREFIX=/mingw64
	export SHELL=/usr/bin/bash HOSTNAME
	export TMPDIR=${TMPDIR:-/tmp}
	export PATH="$HOME/bin:/mingw64/bin:/usr/local/bin:$PATH:/usr/bin/vendor_perl:/usr/bin/core_perl"
	if [[ -z $SSH_ASKPASS ]]; then
		export SSH_ASKPASS=/mingw64/bin/git-askpass.exe DISPLAY=${DISPLAY:-needs-to-be-defined}
	fi
fi

# History: large, no duplicates, kept when several windows are open.
HISTSIZE=50000
HISTFILESIZE=100000
HISTCONTROL=ignoreboth:erasedups
shopt -s histappend

# Aliases
alias ls='ls -F --color=auto --show-control-chars'
alias ll='ls -lh'
alias la='ls -lhA'
alias grep='grep --color=auto'

# mintty (the separate Git Bash window) needs winpty for these programs.
# Windows Terminal doesn't, and winpty would only slow them down there.
if [[ $TERM_PROGRAM == mintty ]]; then
	for __name in node ipython php php5 psql python2.7 winget; do
		type -P "$__name.exe" >/dev/null && alias "$__name=winpty $__name.exe"
	done
	unset __name
else
	unalias node ipython php php5 psql python2.7 winget 2>/dev/null
fi

# Load git's tab completion the first time it is needed.
__load_git_completion() {
	complete -r git gitk 2>/dev/null
	. /mingw64/share/git/completion/git-completion.bash && return 124
}
complete -F __load_git_completion git gitk
