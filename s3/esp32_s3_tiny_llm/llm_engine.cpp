#include "llm_engine.h"
#include <FS.h>
#include <LittleFS.h>
#include <math.h>
#include <string.h>

// ----------------------------------------------------------------------------
// Memory Management Helpers (Prefers 8MB Octal PSRAM)
// ----------------------------------------------------------------------------
void* LLMEngine::safe_malloc(size_t size) {
    void* ptr = nullptr;
    if (psramFound()) {
        ptr = ps_malloc(size);
    }
    if (!ptr) {
        ptr = malloc(size);
    }
    return ptr;
}

void* LLMEngine::safe_calloc(size_t n, size_t size) {
    void* ptr = nullptr;
    if (psramFound()) {
        ptr = ps_calloc(n, size);
    }
    if (!ptr) {
        ptr = calloc(n, size);
    }
    return ptr;
}

void LLMEngine::safe_free(void* ptr) {
    if (ptr) {
        free(ptr);
    }
}

// ----------------------------------------------------------------------------
// Constructor & Destructor
// ----------------------------------------------------------------------------
LLMEngine::LLMEngine() : loaded(false), weights_allocated(false) {
    memset(&transformer, 0, sizeof(Transformer));
    memset(&tokenizer, 0, sizeof(Tokenizer));
    memset(&sampler, 0, sizeof(Sampler));
}

LLMEngine::~LLMEngine() {
    free_run_state(&transformer.state);
    if (weights_allocated && transformer.data) {
        safe_free(transformer.data);
    }
    free_tokenizer(&tokenizer);
    free_sampler(&sampler);
}

// ----------------------------------------------------------------------------
// Transformer Memory Mapping & RunState
// ----------------------------------------------------------------------------
void LLMEngine::memory_map_weights(TransformerWeights *w, Config* p, float* ptr, int shared_weights) {
    int head_size = p->dim / p->n_heads;
    unsigned long long n_layers = p->n_layers;

    w->token_embedding_table = ptr;
    ptr += p->vocab_size * p->dim;
    w->rms_att_weight = ptr;
    ptr += n_layers * p->dim;
    w->wq = ptr;
    ptr += n_layers * p->dim * (p->n_heads * head_size);
    w->wk = ptr;
    ptr += n_layers * p->dim * (p->n_kv_heads * head_size);
    w->wv = ptr;
    ptr += n_layers * p->dim * (p->n_kv_heads * head_size);
    w->wo = ptr;
    ptr += n_layers * (p->n_heads * head_size) * p->dim;
    w->rms_ffn_weight = ptr;
    ptr += n_layers * p->dim;
    w->w1 = ptr;
    ptr += n_layers * p->dim * p->hidden_dim;
    w->w2 = ptr;
    ptr += n_layers * p->hidden_dim * p->dim;
    w->w3 = ptr;
    ptr += n_layers * p->dim * p->hidden_dim;
    w->rms_final_weight = ptr;
    ptr += p->dim;
    ptr += p->seq_len * head_size / 2; // skip freq_cis_real
    ptr += p->seq_len * head_size / 2; // skip freq_cis_imag
    w->wcls = shared_weights ? w->token_embedding_table : ptr;
}

void LLMEngine::malloc_run_state(RunState* s, Config* p) {
    int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
    s->x = (float*)safe_calloc(p->dim, sizeof(float));
    s->xb = (float*)safe_calloc(p->dim, sizeof(float));
    s->xb2 = (float*)safe_calloc(p->dim, sizeof(float));
    s->hb = (float*)safe_calloc(p->hidden_dim, sizeof(float));
    s->hb2 = (float*)safe_calloc(p->hidden_dim, sizeof(float));
    s->q = (float*)safe_calloc(p->dim, sizeof(float));
    s->key_cache = (float*)safe_calloc(p->n_layers * p->seq_len * kv_dim, sizeof(float));
    s->value_cache = (float*)safe_calloc(p->n_layers * p->seq_len * kv_dim, sizeof(float));
    s->att = (float*)safe_calloc(p->n_heads * p->seq_len, sizeof(float));
    s->logits = (float*)safe_calloc(p->vocab_size, sizeof(float));
}

void LLMEngine::free_run_state(RunState* s) {
    safe_free(s->x);
    safe_free(s->xb);
    safe_free(s->xb2);
    safe_free(s->hb);
    safe_free(s->hb2);
    safe_free(s->q);
    safe_free(s->att);
    safe_free(s->logits);
    safe_free(s->key_cache);
    safe_free(s->value_cache);
}

// ----------------------------------------------------------------------------
// Tokenizer Implementation
// ----------------------------------------------------------------------------
static int compare_tokens(const void *a, const void *b) {
    return strcmp(((TokenIndex*)a)->str, ((TokenIndex*)b)->str);
}

bool LLMEngine::build_tokenizer_mem(Tokenizer* t, const uint8_t* bytes, size_t size, int vocab_size) {
    t->vocab_size = vocab_size;
    t->vocab = (char**)safe_malloc(vocab_size * sizeof(char*));
    t->vocab_scores = (float*)safe_malloc(vocab_size * sizeof(float));
    t->sorted_vocab = nullptr;

    for (int i = 0; i < 256; i++) {
        t->byte_pieces[i * 2] = (unsigned char)i;
        t->byte_pieces[i * 2 + 1] = '\0';
    }

    if (!bytes || size < sizeof(int)) return false;
    size_t offset = 0;

    memcpy(&t->max_token_length, bytes + offset, sizeof(int));
    offset += sizeof(int);

    for (int i = 0; i < vocab_size; i++) {
        if (offset + sizeof(float) + sizeof(int) > size) return false;
        memcpy(&t->vocab_scores[i], bytes + offset, sizeof(float));
        offset += sizeof(float);

        int len = 0;
        memcpy(&len, bytes + offset, sizeof(int));
        offset += sizeof(int);

        if (offset + len > size) return false;
        t->vocab[i] = (char*)safe_malloc(len + 1);
        memcpy(t->vocab[i], bytes + offset, len);
        t->vocab[i][len] = '\0';
        offset += len;
    }
    return true;
}

bool LLMEngine::build_tokenizer_file(Tokenizer* t, const char* path, int vocab_size) {
    File file = LittleFS.open(path, "r");
    if (!file) return false;

    size_t size = file.size();
    uint8_t* buf = (uint8_t*)safe_malloc(size);
    if (!buf) { file.close(); return false; }

    file.read(buf, size);
    file.close();

    bool ok = build_tokenizer_mem(t, buf, size, vocab_size);
    safe_free(buf);
    return ok;
}

void LLMEngine::free_tokenizer(Tokenizer* t) {
    if (t->vocab) {
        for (int i = 0; i < t->vocab_size; i++) {
            safe_free(t->vocab[i]);
        }
        safe_free(t->vocab);
    }
    safe_free(t->vocab_scores);
    safe_free(t->sorted_vocab);
}

char* LLMEngine::decode_token(Tokenizer* t, int prev_token, int token) {
    if (token < 0 || token >= t->vocab_size) return (char*)"";
    char *piece = t->vocab[token];
    if (prev_token == 1 && piece[0] == ' ') { piece++; }
    unsigned char byte_val;
    if (sscanf(piece, "<0x%02hhX>", &byte_val) == 1) {
        piece = (char*)t->byte_pieces + byte_val * 2;
    }
    return piece;
}

void LLMEngine::encode_prompt(Tokenizer* t, const char *text, int8_t bos, int8_t eos, int *tokens, int *n_tokens) {
    if (text == nullptr) { *n_tokens = 0; return; }

    if (t->sorted_vocab == nullptr) {
        t->sorted_vocab = (TokenIndex*)safe_malloc(t->vocab_size * sizeof(TokenIndex));
        for (int i = 0; i < t->vocab_size; i++) {
            t->sorted_vocab[i].str = t->vocab[i];
            t->sorted_vocab[i].id = i;
        }
        qsort(t->sorted_vocab, t->vocab_size, sizeof(TokenIndex), compare_tokens);
    }

    char* str_buffer = (char*)safe_malloc((t->max_token_length * 2 + 3) * sizeof(char));
    *n_tokens = 0;

    if (bos) tokens[(*n_tokens)++] = 1; // BOS token

    if (text[0] != '\0') {
        int dummy_prefix = 1;
        TokenIndex tok = { .str = (char*)" " };
        TokenIndex *res = (TokenIndex*)bsearch(&tok, t->sorted_vocab, t->vocab_size, sizeof(TokenIndex), compare_tokens);
        if (res != nullptr) tokens[(*n_tokens)++] = res->id;
    }

    for (const char *c = text; *c != '\0'; c++) {
        sprintf(str_buffer, "%c", *c);
        TokenIndex tok = { .str = str_buffer };
        TokenIndex *res = (TokenIndex*)bsearch(&tok, t->sorted_vocab, t->vocab_size, sizeof(TokenIndex), compare_tokens);
        if (res != nullptr) {
            tokens[(*n_tokens)++] = res->id;
        } else {
            sprintf(str_buffer, "<0x%02X>", (unsigned char)*c);
            tok.str = str_buffer;
            res = (TokenIndex*)bsearch(&tok, t->sorted_vocab, t->vocab_size, sizeof(TokenIndex), compare_tokens);
            if (res != nullptr) {
                tokens[(*n_tokens)++] = res->id;
            } else {
                tokens[(*n_tokens)++] = 0; // UNK
            }
        }
    }

    while (1) {
        float best_score = -1e10;
        int best_id = -1;
        int best_idx = -1;

        for (int i = 0; i < (*n_tokens - 1); i++) {
            sprintf(str_buffer, "%s%s", t->vocab[tokens[i]], t->vocab[tokens[i+1]]);
            TokenIndex tok = { .str = str_buffer };
            TokenIndex *res = (TokenIndex*)bsearch(&tok, t->sorted_vocab, t->vocab_size, sizeof(TokenIndex), compare_tokens);
            if (res != nullptr && t->vocab_scores[res->id] > best_score) {
                best_score = t->vocab_scores[res->id];
                best_id = res->id;
                best_idx = i;
            }
        }

        if (best_idx == -1) break;
        tokens[best_idx] = best_id;
        for (int i = best_idx + 1; i < (*n_tokens - 1); i++) {
            tokens[i] = tokens[i+1];
        }
        (*n_tokens)--;
    }

    if (eos) tokens[(*n_tokens)++] = 2; // EOS
    safe_free(str_buffer);
}

// ----------------------------------------------------------------------------
// Sampler Implementation
// ----------------------------------------------------------------------------
static int sample_compare(const void* a, const void* b) {
    ProbIndex* a_ = (ProbIndex*) a;
    ProbIndex* b_ = (ProbIndex*) b;
    if (a_->prob > b_->prob) return -1;
    if (a_->prob < b_->prob) return 1;
    return 0;
}

void LLMEngine::build_sampler(Sampler* sampler, int vocab_size, float temperature, float topp, unsigned long long rng_seed) {
    sampler->vocab_size = vocab_size;
    sampler->temperature = temperature;
    sampler->topp = topp;
    sampler->rng_state = rng_seed;
    sampler->probindex = (ProbIndex*)safe_malloc(sampler->vocab_size * sizeof(ProbIndex));
}

void LLMEngine::free_sampler(Sampler* sampler) {
    safe_free(sampler->probindex);
}

static unsigned int random_u32(unsigned long long *state) {
    *state ^= *state >> 12;
    *state ^= *state << 25;
    *state ^= *state >> 27;
    return (*state * 0x2545F4914F6CDD1Dull) >> 32;
}

static float random_f32(unsigned long long *state) {
    return (random_u32(state) >> 8) / 16777216.0f;
}

int LLMEngine::sample_token(Sampler* sampler, float* logits) {
    if (sampler->temperature == 0.0f) {
        int max_i = 0;
        float max_p = logits[0];
        for (int i = 1; i < sampler->vocab_size; i++) {
            if (logits[i] > max_p) {
                max_i = i;
                max_p = logits[i];
            }
        }
        return max_i;
    }

    for (int q = 0; q < sampler->vocab_size; q++) {
        logits[q] /= sampler->temperature;
    }

    float max_val = logits[0];
    for (int i = 1; i < sampler->vocab_size; i++) {
        if (logits[i] > max_val) max_val = logits[i];
    }
    float sum = 0.0f;
    for (int i = 0; i < sampler->vocab_size; i++) {
        logits[i] = expf(logits[i] - max_val);
        sum += logits[i];
    }
    for (int i = 0; i < sampler->vocab_size; i++) {
        logits[i] /= sum;
    }

    float coin = random_f32(&sampler->rng_state);
    if (sampler->topp <= 0.0f || sampler->topp >= 1.0f) {
        float cdf = 0.0f;
        for (int i = 0; i < sampler->vocab_size; i++) {
            cdf += logits[i];
            if (coin < cdf) return i;
        }
        return sampler->vocab_size - 1;
    }

    int n0 = 0;
    const float cutoff = (1.0f - sampler->topp) / (sampler->vocab_size - 1);
    for (int i = 0; i < sampler->vocab_size; i++) {
        if (logits[i] >= cutoff) {
            sampler->probindex[n0].index = i;
            sampler->probindex[n0].prob = logits[i];
            n0++;
        }
    }
    qsort(sampler->probindex, n0, sizeof(ProbIndex), sample_compare);

    float cumulative_prob = 0.0f;
    int last_idx = n0 - 1;
    for (int i = 0; i < n0; i++) {
        cumulative_prob += sampler->probindex[i].prob;
        if (cumulative_prob > sampler->topp) {
            last_idx = i;
            break;
        }
    }

    float r = coin * cumulative_prob;
    float cdf = 0.0f;
    for (int i = 0; i <= last_idx; i++) {
        cdf += sampler->probindex[i].prob;
        if (r < cdf) return sampler->probindex[i].index;
    }
    return sampler->probindex[last_idx].index;
}

// ----------------------------------------------------------------------------
// Neural Net Math (RMSNorm, MatMul, Forward Pass)
// ----------------------------------------------------------------------------
static void rmsnorm(float* o, float* x, float* weight, int size) {
    float ss = 0.0f;
    for (int j = 0; j < size; j++) {
        ss += x[j] * x[j];
    }
    ss /= size;
    ss += 1e-5f;
    ss = 1.0f / sqrtf(ss);
    for (int j = 0; j < size; j++) {
        o[j] = weight[j] * (ss * x[j]);
    }
}

static void matmul(float* xout, float* x, float* w, int n, int d) {
    for (int i = 0; i < d; i++) {
        float val = 0.0f;
        for (int j = 0; j < n; j++) {
            val += w[i * n + j] * x[j];
        }
        xout[i] = val;
    }
}

static void softmax_inplace(float* x, int size) {
    float max_val = x[0];
    for (int i = 1; i < size; i++) {
        if (x[i] > max_val) max_val = x[i];
    }
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        x[i] = expf(x[i] - max_val);
        sum += x[i];
    }
    for (int i = 0; i < size; i++) {
        x[i] /= sum;
    }
}

float* LLMEngine::forward(Transformer* t, int token, int pos) {
    Config* p = &t->config;
    TransformerWeights* w = &t->weights;
    RunState* s = &t->state;
    float *x = s->x;
    int dim = p->dim;
    int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
    int kv_mul = p->n_heads / p->n_kv_heads;
    int hidden_dim = p->hidden_dim;
    int head_size = dim / p->n_heads;

    float* content_row = w->token_embedding_table + token * dim;
    memcpy(x, content_row, dim * sizeof(float));

    for (int l = 0; l < p->n_layers; l++) {
        rmsnorm(s->xb, x, w->rms_att_weight + l * dim, dim);

        int loff = l * p->seq_len * kv_dim;
        s->k = s->key_cache + loff + pos * kv_dim;
        s->v = s->value_cache + loff + pos * kv_dim;

        matmul(s->q, s->xb, w->wq + l * dim * dim, dim, dim);
        matmul(s->k, s->xb, w->wk + l * dim * kv_dim, dim, kv_dim);
        matmul(s->v, s->xb, w->wv + l * dim * kv_dim, dim, kv_dim);

        for (int i = 0; i < dim; i += 2) {
            int head_dim = i % head_size;
            float freq = 1.0f / powf(10000.0f, head_dim / (float)head_size);
            float val = pos * freq;
            float fcr = cosf(val);
            float fci = sinf(val);
            int rotn = i < kv_dim ? 2 : 1;
            for (int v = 0; v < rotn; v++) {
                float* vec = (v == 0) ? s->q : s->k;
                float v0 = vec[i];
                float v1 = vec[i+1];
                vec[i]   = v0 * fcr - v1 * fci;
                vec[i+1] = v0 * fci + v1 * fcr;
            }
        }

        for (int h = 0; h < p->n_heads; h++) {
            float* q = s->q + h * head_size;
            float* att = s->att + h * p->seq_len;

            for (int t_step = 0; t_step <= pos; t_step++) {
                float* k = s->key_cache + loff + t_step * kv_dim + (h / kv_mul) * head_size;
                float score = 0.0f;
                for (int i = 0; i < head_size; i++) {
                    score += q[i] * k[i];
                }
                score /= sqrtf(head_size);
                att[t_step] = score;
            }

            softmax_inplace(att, pos + 1);

            float* xb = s->xb + h * head_size;
            memset(xb, 0, head_size * sizeof(float));
            for (int t_step = 0; t_step <= pos; t_step++) {
                float* v = s->value_cache + loff + t_step * kv_dim + (h / kv_mul) * head_size;
                float a = att[t_step];
                for (int i = 0; i < head_size; i++) {
                    xb[i] += a * v[i];
                }
            }
        }

        matmul(s->xb2, s->xb, w->wo + l * dim * dim, dim, dim);
        for (int i = 0; i < dim; i++) x[i] += s->xb2[i];

        rmsnorm(s->xb, x, w->rms_ffn_weight + l * dim, dim);
        matmul(s->hb, s->xb, w->w1 + l * dim * hidden_dim, dim, hidden_dim);
        matmul(s->hb2, s->xb, w->w3 + l * dim * hidden_dim, dim, hidden_dim);

        for (int i = 0; i < hidden_dim; i++) {
            float val = s->hb[i];
            val *= (1.0f / (1.0f + expf(-val)));
            val *= s->hb2[i];
            s->hb[i] = val;
        }

        matmul(s->xb, s->hb, w->w2 + l * dim * hidden_dim, hidden_dim, dim);
        for (int i = 0; i < dim; i++) x[i] += s->xb[i];
    }

    rmsnorm(x, x, w->rms_final_weight, dim);
    matmul(s->logits, x, w->wcls, p->dim, p->vocab_size);
    return s->logits;
}

// ----------------------------------------------------------------------------
// Initialization & Inference Entry Points
// ----------------------------------------------------------------------------
bool LLMEngine::initFromMemory(const uint8_t* model_bytes, size_t model_size,
                              const uint8_t* tok_bytes, size_t tok_size) {
    if (!model_bytes || model_size < sizeof(Config)) return false;

    memcpy(&transformer.config, model_bytes, sizeof(Config));
    int shared_weights = (transformer.config.vocab_size > 0) ? 1 : 0;
    transformer.config.vocab_size = abs(transformer.config.vocab_size);
    transformer.file_size = model_size;

    size_t weights_size = model_size - sizeof(Config);
    // Copy weights directly to 8MB PSRAM for maximum read throughput
    transformer.data = (float*)safe_malloc(weights_size);
    if (!transformer.data) return false;
    weights_allocated = true;

    memcpy(transformer.data, model_bytes + sizeof(Config), weights_size);
    memory_map_weights(&transformer.weights, &transformer.config, transformer.data, shared_weights);
    malloc_run_state(&transformer.state, &transformer.config);

    if (!build_tokenizer_mem(&tokenizer, tok_bytes, tok_size, transformer.config.vocab_size)) {
        return false;
    }

    build_sampler(&sampler, transformer.config.vocab_size, 0.8f, 0.9f, (unsigned long long)millis());
    loaded = true;
    return true;
}

bool LLMEngine::initFromFile(const char* model_path, const char* tok_path) {
    if (!LittleFS.begin(false)) {
        if (!LittleFS.begin(true)) return false;
    }

    File file = LittleFS.open(model_path, "r");
    if (!file) return false;

    if (file.read((uint8_t*)&transformer.config, sizeof(Config)) != sizeof(Config)) {
        file.close();
        return false;
    }

    int shared_weights = (transformer.config.vocab_size > 0) ? 1 : 0;
    transformer.config.vocab_size = abs(transformer.config.vocab_size);
    transformer.file_size = file.size();

    size_t weights_size = transformer.file_size - sizeof(Config);
    transformer.data = (float*)safe_malloc(weights_size);
    if (!transformer.data) {
        file.close();
        return false;
    }
    weights_allocated = true;

    if (file.read((uint8_t*)transformer.data, weights_size) != weights_size) {
        file.close();
        return false;
    }
    file.close();

    memory_map_weights(&transformer.weights, &transformer.config, transformer.data, shared_weights);
    malloc_run_state(&transformer.state, &transformer.config);

    if (!build_tokenizer_file(&tokenizer, tok_path, transformer.config.vocab_size)) {
        return false;
    }

    build_sampler(&sampler, transformer.config.vocab_size, 0.8f, 0.9f, (unsigned long long)millis());
    loaded = true;
    return true;
}

int LLMEngine::generate(const char* prompt, int steps, float temperature, float topp,
                       std::function<bool(const char* piece)> on_token) {
    if (!loaded) return 0;

    sampler.temperature = temperature;
    sampler.topp = topp;

    int* prompt_tokens = (int*)safe_malloc((strlen(prompt) + 3) * sizeof(int));
    int num_prompt_tokens = 0;
    encode_prompt(&tokenizer, prompt, 1, 0, prompt_tokens, &num_prompt_tokens);

    if (num_prompt_tokens < 1) {
        safe_free(prompt_tokens);
        return 0;
    }

    if (steps <= 0 || steps > transformer.config.seq_len) {
        steps = transformer.config.seq_len;
    }

    int token = prompt_tokens[0];
    int next_tok = 0;
    int pos = 0;
    int tokens_generated = 0;

    while (pos < steps) {
        // Forward pass
        float* logits = forward(&transformer, token, pos);

        if (pos < num_prompt_tokens - 1) {
            next_tok = prompt_tokens[pos + 1];
        } else {
            next_tok = sample_token(&sampler, logits);
        }
        pos++;
        tokens_generated++;

        // Stop on EOS or BOS
        if (next_tok == 1 || next_tok == 2) break;

        char* piece = decode_token(&tokenizer, token, next_tok);
        token = next_tok;

        if (on_token) {
            bool keep_going = on_token(piece);
            if (!keep_going) break;
        }

        // Yield to ESP32 RTOS watchdog
        yield();
    }

    safe_free(prompt_tokens);
    return tokens_generated;
}
