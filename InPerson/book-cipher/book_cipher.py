#!/usr/bin/env python3
"""
Book Cipher Converter App

Converts plain text messages into book cipher format using a mapping file,
and decrypts book cipher messages back to plain text while preserving whitespace layout.
"""

import os
import re
import argparse


def parse_mapping(filepath):
    """
    Parse a mapping file containing 'word: code' definitions.
    Returns:
        enc_map (dict): word -> code
        dec_map (dict): code -> word
    """
    enc_map = {}
    dec_map = {}
    
    if not os.path.exists(filepath):
        raise FileNotFoundError(f"Mapping file not found: {filepath}")

    with open(filepath, 'r', encoding='utf-8') as f:
        for line in f:
            line_str = line.strip()
            if not line_str or line_str.startswith('H-') or line_str == 'Calibration:':
                continue
            if ':' in line_str:
                parts = line_str.split(':', 1)
                key = parts[0].strip()
                val = parts[1].strip()
                
                # Strip inline comment descriptions if present, e.g., 'security* (*ing at start of message)'
                clean_key = re.sub(r'\s*\*.*$', '', key).strip()
                
                enc_map[key] = val
                enc_map[clean_key] = val
                dec_map[val] = clean_key

    return enc_map, dec_map


def encrypt_message(text, enc_map):
    """
    Encrypt text by replacing recognized words with book cipher codes,
    preserving exact whitespace and newline layout.
    """
    lines = []
    for line in text.splitlines():
        # Split tokens preserving space delimiters
        tokens = re.split(r'(\s+)', line)
        encrypted_tokens = []
        for token in tokens:
            if not token.strip():
                encrypted_tokens.append(token)
            else:
                # Direct match, or case-insensitive fallback if exact match not found
                code = enc_map.get(token)
                if code is None:
                    code = enc_map.get(token.lower(), token)
                encrypted_tokens.append(code)
        lines.append(''.join(encrypted_tokens))
    return '\n'.join(lines)


def decrypt_message(text, dec_map):
    """
    Decrypt book cipher text by replacing codes with original words,
    preserving exact whitespace and newline layout.
    """
    lines = []
    for line in text.splitlines():
        tokens = re.split(r'(\s+)', line)
        decrypted_tokens = []
        for token in tokens:
            if not token.strip():
                decrypted_tokens.append(token)
            else:
                word = dec_map.get(token, token)
                decrypted_tokens.append(word)
        lines.append(''.join(decrypted_tokens))
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description="Book Cipher Converter")
    parser.add_argument("--mapping", "-m", default="mapping.txt", help="Path to mapping.txt file")
    parser.add_argument("--input", "-i", default="message.txt", help="Path to input file")
    parser.add_argument("--output", "-o", default="message.encrypted.txt", help="Path to output file")
    parser.add_argument("--decrypt", "-d", action="store_true", help="Decrypt input file instead of encrypting")

    args = parser.parse_args()

    # Determine base directory relative to script if default relative paths given
    base_dir = os.path.dirname(os.path.abspath(__file__))
    mapping_path = args.mapping if os.path.isabs(args.mapping) else os.path.join(base_dir, args.mapping)
    input_path = args.input if os.path.isabs(args.input) else os.path.join(base_dir, args.input)
    output_path = args.output if os.path.isabs(args.output) else os.path.join(base_dir, args.output)

    print(f"Loading mapping from: {mapping_path}")
    enc_map, dec_map = parse_mapping(mapping_path)

    print(f"Reading input from: {input_path}")
    with open(input_path, 'r', encoding='utf-8') as f:
        content = f.read()

    if args.decrypt:
        print("Decrypting message...")
        result = decrypt_message(content, dec_map)
    else:
        print("Encrypting message...")
        result = encrypt_message(content, enc_map)

    with open(output_path, 'w', encoding='utf-8') as f:
        f.write(result)

    print(f"Result saved to: {output_path}")


if __name__ == "__main__":
    main()
