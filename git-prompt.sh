# Git Bash prompt. Git for Windows sources this file instead of building its
# own prompt (see /etc/profile.d/git-prompt.sh).
#
# Process starts are very slow on this machine, so nothing here may use
# $(...), pipes or external programs on the normal path.

# Sets __gp_git to the branch (or short commit) plus any operation in progress.
__gp_find_git() {
	__gp_git=
	local dir=$PWD gitdir= head= ref= op=

	while [[ -n $dir ]]; do
		# Never probe //server/.git: Windows would go looking for a network share.
		[[ $dir == //* && ${dir#//} != */* ]] && return
		if [[ -f $dir/.git/HEAD ]]; then
			gitdir=$dir/.git
			break
		elif [[ -f $dir/.git ]]; then
			# Worktrees and submodules: .git is a file that points elsewhere.
			read -r gitdir <"$dir/.git"
			gitdir=${gitdir%$'\r'}
			gitdir=${gitdir#gitdir: }
			[[ $gitdir == /* || $gitdir == [A-Za-z]:* ]] || gitdir=$dir/$gitdir
			break
		fi
		[[ $dir == */* ]] || return
		dir=${dir%/*}
	done
	[[ -n $gitdir && -r $gitdir/HEAD ]] || return

	read -r head <"$gitdir/HEAD"
	head=${head%$'\r'}

	if [[ -d $gitdir/rebase-merge ]]; then
		op=rebase
		[[ -r $gitdir/rebase-merge/head-name ]] && read -r ref <"$gitdir/rebase-merge/head-name"
	elif [[ -d $gitdir/rebase-apply ]]; then
		op=rebase
		[[ -r $gitdir/rebase-apply/head-name ]] && read -r ref <"$gitdir/rebase-apply/head-name"
	elif [[ -f $gitdir/MERGE_HEAD ]]; then
		op=merge
	elif [[ -f $gitdir/CHERRY_PICK_HEAD ]]; then
		op=cherry-pick
	elif [[ -f $gitdir/REVERT_HEAD ]]; then
		op=revert
	elif [[ -f $gitdir/BISECT_LOG ]]; then
		op=bisect
	fi

	if [[ $ref != refs/* ]]; then
		if [[ $head == 'ref: refs/heads/.invalid' ]]; then
			# Reftable repositories keep HEAD elsewhere; only git can read it.
			ref=$(git symbolic-ref -q HEAD 2>/dev/null || git rev-parse --short HEAD 2>/dev/null)
		elif [[ $head == 'ref: '* ]]; then
			ref=${head#ref: }
		else
			ref=@${head:0:8}
		fi
	fi

	ref=${ref#refs/heads/}
	__gp_git=${ref//[[:cntrl:]]/}${op:+ ($op)}
}

# Runs before every prompt.
__gp_prompt() {
	local status=$? now=${EPOCHREALTIME//[!0-9]/} ms s

	__gp_ok= __gp_fail= __gp_time=
	if ((status)); then __gp_fail=$status; else __gp_ok=1; fi

	if [[ -n $__gp_start ]]; then
		ms=$(((now - __gp_start) / 1000)) s=$((ms / 1000))
		if ((s >= 3600)); then
			__gp_time="$((s / 3600))h $((s % 3600 / 60))m"
		elif ((s >= 60)); then
			__gp_time="$((s / 60))m $((s % 60))s"
		elif ((s >= 2)); then
			__gp_time="$s.$((ms % 1000 / 100))s"
		fi
		__gp_start=
	fi

	__gp_venv=${VIRTUAL_ENV_PROMPT:-${VIRTUAL_ENV##*[/\\]}}
	__gp_find_git
	return $status
}

# Expanded in the shell itself just before a command runs: notes the start time
# and prints nothing.
__gp_none=()
PS0='${__gp_none[__gp_start=${EPOCHREALTIME//[!0-9]/}]}'

[[ ${PROMPT_COMMAND[*]} == *__gp_prompt* ]] || PROMPT_COMMAND="__gp_prompt${PROMPT_COMMAND:+; $PROMPT_COMMAND}"

# The prompt shows the Python environment itself, below.
export VIRTUAL_ENV_DISABLE_PROMPT=1

# Icons as raw UTF-8 bytes, so they don't depend on the locale at load time.
# VS Code's default font lacks the Nerd Font icons, so it gets none.
if [[ $TERM_PROGRAM == vscode ]]; then
	__gp_dir_icon= __gp_git_icon='on '
else
	__gp_dir_icon=$'\xef\x81\xbc ' __gp_git_icon=$'\xee\x82\xa0 '
fi

# Palette colours, so the prompt follows the terminal's theme (Gruvbox Dark).
PS1='\[\e]0;\w\a\]\n'
PS1+='\[\e[1;93m\]${__gp_dir_icon}\w\[\e[0m\]'
PS1+='\[\e[96m\]${__gp_git:+  ${__gp_git_icon}${__gp_git}}'
PS1+='\[\e[95m\]${__gp_venv:+  (${__gp_venv})}'
PS1+='\[\e[90m\]${__gp_time:+  ${__gp_time}}'
PS1+='\[\e[91m\]${__gp_fail:+  exit ${__gp_fail}}\n'
PS1+='\[\e[1;92m\]${__gp_ok:+'$'\xe2\x9d\xaf''}\[\e[91m\]${__gp_fail:+'$'\xe2\x9d\xaf''}\[\e[0m\] '
PS2='\[\e[90m\]'$'\xe2\x80\xa6''\[\e[0m\] '
