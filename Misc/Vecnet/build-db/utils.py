"""A set of tools for testing & creating the CTF like importing and inverting embeddings, creating and fetching the DB, etc."""

import vec2text
import torch
import chromadb
from invert import load_and_invert

def get_gtr_embeddings(text, model, tokenizer, device="cpu") -> torch.Tensor:
    """Create a tensor from a string of text given a model and tokenizer"""
    inputs = tokenizer(
        text, return_tensors="pt", max_length=32,
        truncation=True, padding=True
    ).to(device)
    with torch.no_grad():
        embeddings = model.call_embedding_model(
            input_ids=inputs["input_ids"],
            attention_mask=inputs["attention_mask"],
        )
    return embeddings

def create_embeddings(text: str) -> dict[str, list[float]]:
    """
    Return a dict of a passed string as a key and gtr embeddings gathered from get_gtr_embeddings as the value.
    Uses vec2text pre-trained inversion and correct models: gtr__nq__32 and __correct.
    """
    torch.set_default_device('cpu')
    inversion_model = vec2text.models.InversionModel.from_pretrained("jxm/gtr__nq__32",low_cpu_mem_usage=False)
    corrector_model = vec2text.models.CorrectorEncoderModel.from_pretrained("jxm/gtr__nq__32__correct",low_cpu_mem_usage=False)

    corrector = vec2text.load_corrector(inversion_model, corrector_model)

    # grab the tokenizer that matches GTR used inside the inversion model (corrector)
    tokenizer = corrector.inversion_trainer.model.embedder_tokenizer

    # get embeddings
    embeddings = get_gtr_embeddings(
        text=text,
        model=corrector.inversion_trainer.model,
        tokenizer=tokenizer,
    )
    # convert torch tensor to numpy array and then to python list
    embeddings = embeddings.detach().cpu().numpy().tolist()
    return {text:embeddings}

def create_collection(client, name_of_collection: str):
    """Creates chromadb collection"""
    return client.get_or_create_collection(
        name=name_of_collection,
        embedding_function=None # providing embeddings manually
    )


def store_embeddings_only(client, name_of_collection: str, embedding: list[float]):
    """For the information players should be performing an inversion attack on,
    they should only have access to the embeddings, so the plaintext is not passed
    as a "document" to the collection, only the pre-computed embeddings"""
    collection = client.get_collection(name=name_of_collection, embedding_function=None)
    collection.add(
        ids="user_password_requirements",
        embeddings=embedding,
        metadatas=[{"type": "embedding_only", "embedding_fn": "jxm/gtr__nq__32"}]
    )

def store_embeddings_and_plaintext(client, name_of_collection: str, id: str, string: str, embeddings: list[list[float]]):
    """For clues and information meant to deconstruct the puzzle in conjunction with the inverted text,
    players should be able to discover plaintext information in the db's collection as well."""

    """Note that embeddings are also handled manually and passed here instead of allowing
    chromaDB to embed text itself. This is to sidestep chromaDB's complaints of
    dimensionality issues when trying to pass in the gtr__nq__32-encoded embeddings
    intended for the inversion attack."""

    collection = client.get_collection(name=name_of_collection, embedding_function=None)
    collection.add(
        ids=id,
        embeddings=embeddings,
        documents=string,
        metadatas=[{"type": "plaintext", "embedding_fn": "jxm/gtr__nq__32"}]
    )


def make_query(client, name_of_collection: str, id: str, printEmbeddings: bool=False) -> dict:
    collection = client.get_collection(name=name_of_collection)
    if printEmbeddings:
        query = collection.get(ids=id, include=["documents", "embeddings", "metadatas"])
    else:
        query = collection.get(ids=id, include=["documents", "metadatas"])
    return query