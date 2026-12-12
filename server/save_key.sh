#!/usr/bin/env bash
# 只在当前 WSL 用户的主目录保存密钥，不将它写进仓库或命令历史。
set -eu
umask 077
dir="$HOME/.config/ai_sdk_Chat"
mkdir -p "$dir"
if [[ -e "$dir/sensenova.key" ]]; then
    read -r -p '已保存密钥，确认覆盖吗？[y/N] ' answer
    [[ "$answer" == y || "$answer" == Y ]] || exit 0
fi
read -r -s -p '粘贴商汤 API Key（输入隐藏），然后按回车 ' key
printf '\n'
if [[ -z "$key" || "$key" =~ [[:space:]] ]]; then
    echo '密钥为空或含空白字符，未保存。' >&2
    exit 1
fi
tmp=$(mktemp "$dir/.sensenova.XXXXXXXX")
trap 'rm -f -- "$tmp"' EXIT
printf '%s\n' "$key" > "$tmp"
mv -T -- "$tmp" "$dir/sensenova.key"
echo '已保存。下次启动聊天服务时生效。'
