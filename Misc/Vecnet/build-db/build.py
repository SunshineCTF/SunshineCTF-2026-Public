"""Build the chroma folder"""
from utils import *

print("connecting to chromadb client")
client = chromadb.HttpClient(host='chromadb', port=8000)

strings_to_embed_only = ["The user's first and last initials, three special characters, followed by the magic string."]
strings_to_store_regular = ["d8dd241199d2617765d7613fdd1df5358297b55f258647fe463de586bbfe3ebf", "sunshinectf8_"]
embedded_only = []
strings_plus_embedded = dict()

print("creating collection")
create_collection(client, "VecNetDB")

"""For strings that we want to store as embeddings only, we use the current string as the key of the returned
value of create_embeddings and append it (a tensor represented as a list of floats) to a list.
For strings that we'd like to be seen in plaintext in Chroma, we update a dictionary where strings
act as keys.
"""
print("creating embeddings")
for s in strings_to_embed_only:
    embedding = create_embeddings(s)
    embedded_only.append(embedding[s])
for s in strings_to_store_regular:
    strings_plus_embedded.update(create_embeddings(s))

print("storing embeddings")
store_embeddings_only(client, "VecNetDB", embedded_only[0])

print("storing plaintext data")
id_names = ["user_hash_sha256", "magic_string"]
for i, (string, embeddings) in enumerate(strings_plus_embedded.items()):
    store_embeddings_and_plaintext(client, "VecNetDB", id_names[i], string, embeddings)

print("database finished building!")