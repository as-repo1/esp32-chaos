#pragma once
#include <Arduino.h>
#include <functional>

// ----------------------------------------------------------------------------
// Transformer Configuration & Data Structures
// ----------------------------------------------------------------------------
typedef struct {
    int dim;        // transformer dimension
    int hidden_dim; // for ffn layers
    int n_layers;   // number of layers
    int n_heads;    // number of query heads
    int n_kv_heads; // number of key/value heads
    int vocab_size; // vocabulary size
    int seq_len;    // max sequence length
} Config;

typedef struct {
    float* token_embedding_table;
    float* rms_att_weight;
    float* rms_ffn_weight;
    float* wq;
    float* wk;
    float* wv;
    float* wo;
    float* w1;
    float* w2;
    float* w3;
    float* rms_final_weight;
    float* wcls;
} TransformerWeights;

typedef struct {
    float *x;
    float *xb;
    float *xb2;
    float *hb;
    float *hb2;
    float *q;
    float *k;
    float *v;
    float *att;
    float *logits;
    float* key_cache;
    float* value_cache;
} RunState;

typedef struct {
    Config config;
    TransformerWeights weights;
    RunState state;
    float* data;
    size_t file_size;
} Transformer;

typedef struct {
    char *str;
    int id;
} TokenIndex;

typedef struct {
    char** vocab;
    float* vocab_scores;
    TokenIndex *sorted_vocab;
    int vocab_size;
    unsigned int max_token_length;
    unsigned char byte_pieces[512];
} Tokenizer;

typedef struct {
    float prob;
    int index;
} ProbIndex;

typedef struct {
    int vocab_size;
    ProbIndex* probindex;
    float temperature;
    float topp;
    unsigned long long rng_state;
} Sampler;

// ----------------------------------------------------------------------------
// LLMEngine Class
// ----------------------------------------------------------------------------
class LLMEngine {
public:
    LLMEngine();
    ~LLMEngine();

    // Initialize from embedded Flash memory byte arrays
    bool initFromMemory(const uint8_t* model_bytes, size_t model_size,
                        const uint8_t* tok_bytes, size_t tok_size);

    // Initialize from LittleFS filesystem files
    bool initFromFile(const char* model_path, const char* tok_path);

    // Generation function with per-token streaming callback
    // Return false from on_token callback to abort early
    int generate(const char* prompt, int steps, float temperature, float topp,
                 std::function<bool(const char* piece)> on_token);

    const Config& getConfig() const { return transformer.config; }
    bool isLoaded() const { return loaded; }

private:
    Transformer transformer;
    Tokenizer tokenizer;
    Sampler sampler;
    bool loaded;
    bool weights_allocated;

    void* safe_malloc(size_t size);
    void* safe_calloc(size_t n, size_t size);
    void  safe_free(void* ptr);

    void malloc_run_state(RunState* s, Config* p);
    void free_run_state(RunState* s);
    void memory_map_weights(TransformerWeights *w, Config* p, float* ptr, int shared_weights);

    bool build_tokenizer_mem(Tokenizer* t, const uint8_t* bytes, size_t size, int vocab_size);
    bool build_tokenizer_file(Tokenizer* t, const char* path, int vocab_size);
    void free_tokenizer(Tokenizer* t);
    char* decode_token(Tokenizer* t, int prev_token, int token);
    void encode_prompt(Tokenizer* t, const char *text, int8_t bos, int8_t eos, int *tokens, int *n_tokens);

    void build_sampler(Sampler* sampler, int vocab_size, float temperature, float topp, unsigned long long rng_seed);
    void free_sampler(Sampler* sampler);
    int  sample_token(Sampler* sampler, float* logits);

    float* forward(Transformer* t, int token, int pos);
};
