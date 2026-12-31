import vec2text
import torch

def get_gtr_embeddings(text_list, model, tokenizer, device="cpu") -> torch.Tensor:
    inputs = tokenizer(
        text_list, return_tensors="pt", max_length=128,
        truncation=True, padding=True
    ).to(device)
    with torch.no_grad():
        embeddings = model.call_embedding_model(
            input_ids=inputs["input_ids"],
            attention_mask=inputs["attention_mask"],
        )
    return embeddings

def create_embeddings(text_list: list[str]) -> list[float]:
    """Create token embeddings from a text list based on the vec2text pre-trained inversion and corrector models."""
    torch.set_default_device('cpu')
    inversion_model = vec2text.models.InversionModel.from_pretrained("jxm/gtr__nq__32")
    corrector_model = vec2text.models.CorrectorEncoderModel.from_pretrained("jxm/gtr__nq__32__correct")

    corrector = vec2text.load_corrector(inversion_model, corrector_model)

    # grab the tokenizer that matches GTR used inside the inversion model (corrector)
    tokenizer = corrector.inversion_trainer.model.embedder_tokenizer

    # get embeddings
    embeddings = get_gtr_embeddings(
        text_list,
        corrector.inversion_trainer.model,
        tokenizer,
    )
    # convert torch tensor to numpy array and then to python list
    return embeddings.detach().cpu().numpy().tolist()

def load_and_invert(embeddings: torch.Tensor) -> list[str]:
    torch.set_default_device('cpu')
    inversion_model = vec2text.models.InversionModel.from_pretrained("jxm/gtr__nq__32")
    corrector_model = vec2text.models.CorrectorEncoderModel.from_pretrained("jxm/gtr__nq__32__correct")
    corrector = vec2text.load_corrector(inversion_model, corrector_model)

    embeddings = torch.tensor(embeddings, dtype=torch.float32)

    return vec2text.invert_embeddings(embeddings=embeddings, 
                                      corrector=corrector, 
                                      num_steps=4, 
                                      sequence_beam_width=5)