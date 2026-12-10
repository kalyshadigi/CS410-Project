## AI Changelog
>For major project work involving substantial AI assistance, teams should maintain a concise AI
>Engineering Log documenting meaningful uses of AI. The log should focus on important engineering
>interactions rather than recording every prompt. Entries should identify, when appropriate:
>- what problem the team was trying to solve;
>- why AI was used;
>- what the AI recommended;
>- whether the recommendation was accepted, modified, or rejected;
>- why the team made that decision; and
>- how the result was verified.
>  
>Students should not assume that submitting a transcript of AI prompts is a substitute for engineering reasoning

12/5/26 - While attempting to sort out multiple copies of items, AI was utilized to find sources, and for error checking on compile time errors. AI recommended minimal changes outside of pointing out various spelling and syntax errors. Recommendations were accepted and tested through rigorous manual testing. 
AI was further used to assist in finalizing new copies and ID tests, where it suggested edge cases to test along with minor syntax changes. Recommendations were accepted and brought into the tests where they were then run. 

12/9/26 - Password hashing reqired a new external library called sodium, which in turn broke our CI as it needed to be updated to include that in its build.
in an effort to save time and trial and error AI was consulted on what changes needed to be made to get the new library to build in CI. AI changes were accepted and will be tested as soon as tests are passes in github actions.